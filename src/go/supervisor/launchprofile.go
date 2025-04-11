package main

import (
	"encoding/json"
	"fmt"
	"io"
	"log/slog"
	"os"
	"os/exec"
	"os/user"
	"regexp"
	"runtime"
	"sort"
	"strconv"
	"strings"
)

// Well-known project IDs for sessions. See RSessionContext.hpp.
const (
	ProjectNone            = "cfc78a31"
	ProjectVSCode          = "3c9ab5a7"
	ProjectJupyterLab      = "21f2ed72"
	ProjectJupyterNotebook = "2cb256d2"
	ProjectPositron        = "6ae9dc1b"

	// Special project ID for R Scripts.
	ProjectScript = "f468a750"
)

// Describes various requirements for launching a process or session.
type LaunchProfile struct {
	Context        SessionContext `json:"context"`
	EncryptionKey  string         `json:"encryptionKey,omitempty"`
	Password       string         `json:"password"`
	ExecutablePath string         `json:"executablePath"`
	Config         ProcessConfig  `json:"config"`
}

// Define a regex for bash reserved characters
var bashReservedChar = regexp.MustCompile(`[!$&'()*,:;<=>?@[\\\]^|{}~]`)

// ReadLaunchProfile reads a launch profile from a reader, usually standard
// input. In addition to the input itself, some environment variables control
// aspects of the output profile, and so getEnv is usually [os.Getenv].
func ReadLaunchProfile(r io.Reader, getEnv func(string) string) (*LaunchProfile, error) {
	// If we get passed os.Stdin, make sure it's open.
	if f, ok := r.(*os.File); ok {
		info, err := f.Stat()
		if err != nil {
			return nil, err
		}
		if info.Mode()&os.ModeNamedPipe == 0 {
			return nil, fmt.Errorf("stdin is not a pipe")
		}
	}
	p := &LaunchProfile{}
	if err := json.NewDecoder(r).Decode(p); err != nil {
		return nil, err
	}
	// Drop shell escaping from the arguments. We're not a shell script.
	args := p.Config.Args
	for i := range args {
		args[i] = strings.ReplaceAll(args[i], `\`, "")
	}
	// Emulate rserver-launcher's environment variable overrides for the
	// profile's associated user, when present.
	if p.Context.Username == "" {
		return p, nil
	}
	if p.Config.Env == nil {
		p.Config.Env = make(map[string]string, 5)
	}
	p.Config.Env["USER"] = p.Context.Username
	p.Config.Env["LOGNAME"] = p.Context.Username
	if getEnv("PATH") != "" {
		p.Config.Env["PATH"] = getEnv("PATH")
	}
	if getEnv("LANG") != "" {
		p.Config.Env["LANG"] = getEnv("LANG")
	}
	// Unlike rserver-launcher, we set $HOME early for variable expansion.
	//
	// Unfortunately, the Local Launcher plugin doesn't set $HOME, so we
	// have to look it up. With CGO disabled we won't get NSS users, either,
	// so we fall back to calling getent as a last resort.
	var homeDir string
	if getEnv("HOME") != "" {
		homeDir = getEnv("HOME")
	}
	if homeDir == "" || os.Getuid() == 0 {
		// Swallow errors, this is best effort.
		if u, err := user.Lookup(p.Context.Username); err == nil {
			homeDir = u.HomeDir
		} else {
			homeDir, _ = getentHomeDir(p.Context.Username)
		}
	}
	if homeDir != "" {
		p.Config.Env["HOME"] = homeDir
	}
	return p, nil
}

// ForwardEnv appends a set of environment variables to the current profile.
func (p *LaunchProfile) ForwardEnv(environ []string) {
	if p.Config.Env == nil {
		p.Config.Env = make(map[string]string, len(environ))
	}
	for _, env := range environ {
		k, v, _ := strings.Cut(env, "=")
		if _, exists := p.Config.Env[k]; !exists {
			p.Config.Env[k] = v
		}
	}
}

// AdhocJobCommand generates the final exec.Cmd structure for the given launch profile.
func (p *LaunchProfile) AdhocJobCommand(lgr *slog.Logger, dir string) *exec.Cmd {
	dir = expandAndResolve(dir, p.Config.Env)
	if dir != "" {
		p.Config.Env["PWD"] = dir
	}

	args := p.Config.Args
	for i := range args {
		args[i] = expandAndResolve(args[i], p.Config.Env)
	}

	initScript := findInitScript(lgr, p.Config.Env)
	adhocJobCommand := buildAdhocJobCommand(lgr, p.Config.Env, p.ExecutablePath, args)

	// assemble args
	var cmdArgs []string
	if initScript != "" {
		cmdArgs = append(cmdArgs, "--rcfile", initScript)
	}
	cmdArgs = append(cmdArgs, "-l")
	cmdArgs = append(cmdArgs, "-c", adhocJobCommand)

	// assmeble the command
	lgr.Debug("Job command", "command", adhocJobCommand, "cmdArgs", cmdArgs)
	cmd := exec.Command("/bin/bash", cmdArgs...)
	cmd.Env = environ(p.Config.Env)
	cmd.Dir = dir
	if p.Config.Stdin != "" {
		cmd.Stdin = strings.NewReader(p.Config.Stdin)
	}
	return cmd
}

// Mirrors the process configuration from the core C++ libraries. This
// implementation has no support for the "stream behavior" parameter or
// tradtional process rlimits; neither are applicable to Launcher jobs.
type ProcessConfig struct {
	Args  []string          `json:"args"`
	Env   map[string]string `json:"environment"`
	Stdin string            `json:"stdInput"`

	// The working directory for the process. Note that this is not part of
	// the C++ implementation.
	Dir string `json:"-"`
}

// Describes aspects of the session "context".
type SessionContext struct {
	ID        string
	Username  string
	ProjectID string
	UserID    uint32
}

// SessionID returns the global identifier for this session context.
func (c *SessionContext) SessionID() string {
	userID := fmt.Sprintf("%05x", (c.UserID*228417)%1048576)[:5]
	return c.ID + userID + c.ProjectID
}

// MarshalJSON implements custom JSON serialisation for the session context
// object.
func (c *SessionContext) MarshalJSON() ([]byte, error) {
	var userID string
	if c.UserID != 0 {
		userID = fmt.Sprintf("%05x", (c.UserID*228417)%1048576)[:5]
	}
	raw := rawContext{
		ID:       c.ID,
		Username: c.Username,
		Project:  userID + c.ProjectID,
	}
	return json.Marshal(raw)
}

// UnmarshalJSON implements custom JSON deserialisation for the session context
// object.
func (c *SessionContext) UnmarshalJSON(d []byte) error {
	raw := rawContext{}
	if err := json.Unmarshal(d, &raw); err != nil {
		return err
	}
	projectId := raw.Project
	var uid uint32
	if len(raw.Project) == 13 {
		projectId = raw.Project[5:]
		userID, _ := strconv.ParseUint(raw.Project[:5], 16, 32)
		uid = uint32((userID * 431041) % 1048576)
	}
	*c = SessionContext{
		ID:        raw.ID,
		Username:  raw.Username,
		UserID:    uid,
		ProjectID: projectId,
	}
	return nil
}

type rawContext struct {
	ID       string `json:"id"`
	Username string `json:"username"`
	Project  string `json:"project"`
}

// environ emits a sorted slice of the given environment variables in a format
// matching os.Environ().
func environ(env map[string]string) []string {
	var environ []string
	for k, v := range env {
		environ = append(environ, k+"="+v)
	}
	sort.Strings(environ)
	return environ
}

// expandAndResolve expands environment variables in the given string. It also
// handles expanding ~ into $HOME, when present.
func expandAndResolve(s string, env map[string]string) string {
	if strings.HasPrefix(s, "~") && env["HOME"] != "" {
		s = strings.Replace(s, "~", env["HOME"], 1)
	}
	return os.Expand(s, func(k string) string {
		return env[k]
	})
}

// getentHomeDir will call out to the getent program to get a user's home
// directory on Linux. This is useful when CGO is disabled but we still need to
// know about NSS-backed users.
func getentHomeDir(username string) (string, error) {
	if runtime.GOOS != "linux" {
		return "", nil
	}
	out, err := exec.Command("getent", "passwd", username).Output()
	if err != nil {
		return "", fmt.Errorf("failed to getent for user %q: %w",
			username, err)
	}
	// Example output: "test:x:1000:1000:Test User,,,:/home/test:/bin/bash"
	f := strings.SplitN(strings.TrimSpace(string(out)), ":", 10)
	for len(f) < 5 {
		return "", fmt.Errorf("malformed getent output: %q", string(out))
	}
	return f[5], nil
}

// escapeBashArgs escapes bash reserved characters in the given arguments
func escapeBashArgs(args []string) []string {
	escapedArgs := make([]string, len(args))
	for i, arg := range args {
		if arg == "" {
			escapedArgs[i] = ""
			continue
		}
		escaped := bashReservedChar.ReplaceAllStringFunc(arg, func(match string) string {
			return `\` + match
		})
		if strings.Contains(escaped, " ") {
			escaped = fmt.Sprintf(`"%s"`, escaped)
		}
		escapedArgs[i] = escaped
	}

	return escapedArgs
}

// builds the command to run the job
func buildAdhocJobCommand(lgr *slog.Logger, env map[string]string, executablePath string, args []string) string {
	var shellCommands []string
	if module, ok := env["RSTUDIO_R_MODULE"]; ok {
		lgr.Debug("Found RSTUDIO_R_MODULE, adding to shell command: " + module)
		shellCommands = append(shellCommands, fmt.Sprintf("module load %s", module))
	}

	escapedArgs := escapeBashArgs(args)
	if len(shellCommands) > 0 {
		// prepend each shell command to the command
		shellCommands = append(shellCommands, fmt.Sprintf("exec %s %s", executablePath, strings.Join(escapedArgs, " ")))
		return strings.Join(shellCommands, " && ")
	} else if len(escapedArgs) > 0 {
		// no shell commands, just return the command
		return fmt.Sprintf("%s %s", executablePath, strings.Join(escapedArgs, " "))
	} else {
		// no shell commands and no args, just return the command
		return executablePath
	}
}

// findInitScript checks for the presence of .bashrc in the users home or a file defined by RSTUDIO_R_MODULE_SCRIPT
func findInitScript(lgr *slog.Logger, env map[string]string) string {
	if scriptPath, ok := env["RSTUDIO_R_MODULE_SCRIPT"]; ok {
		if _, err := os.Stat(scriptPath); err == nil {
			lgr.Debug("Found RSTUDIO_R_MODULE_SCRIPT, adding to shell command: " + scriptPath)
			return scriptPath
		} else {
			lgr.Error("RSTUDIO_R_MODULE_SCRIPT does not exist", "path", scriptPath)
		}
	}

	homeBashRcPath := env["HOME"] + "/.bashrc"
	if _, err := os.Stat(homeBashRcPath); err == nil {
		lgr.Debug("Found " + homeBashRcPath + " adding to shell command.")
		return homeBashRcPath
	}

	return ""
}
