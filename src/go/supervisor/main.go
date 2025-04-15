package main

import (
	"bytes"
	"context"
	"flag"
	"fmt"
	"io"
	"log/slog"
	"os"
	"os/exec"
	"os/signal"
	"path/filepath"
	"strings"
	"syscall"
	"time"

	"github.com/rstudio/rstudio-pro/src/go/rpc"
	"github.com/rstudio/rstudio-pro/src/go/slogger"
	"github.com/zcalusic/sysinfo"
)

func main() {

	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintf(os.Stderr, "Unable to read input: %v\n", err)
		os.Exit(1)
	}
	inputReader := strings.NewReader(string(input))

	profile, err := ReadLaunchProfile(inputReader, os.Getenv)

	if err != nil {
		// Emulate rserver-launcher's error message for this scenario.
		fmt.Fprintf(os.Stderr, "Unable to parse input: %v\n", err)
		os.Exit(1)
	}
	options, _ := ParseOptions(os.Args, flag.ExitOnError, &profile.Context)
	lgr := slogger.NewDefault(options.LogLevel)
	slog.SetDefault(lgr)

	lgr.Debug("Session: ", "projectId", profile.Context.ProjectID)
	switch profile.Context.ProjectID {
	// We could use an if-else here, but we may need to perform additional
	// actions for each session in the future.
	case ProjectScript:
		var code, err = StartAdhocJob(lgr, options, profile)
		if err != nil {
			lgr.Error("Error running adhoc job", "error", err.Error())
		}
		os.Exit(code)
	default:
		StartRserverLauncher(lgr, input)
	}
}

func StartAdhocJob(lgr *slog.Logger, options *Options, profile *LaunchProfile) (int, error) {
	if profile.Config.Env["RSTUDIO_R_MODULE"] != "" {
		lgr.Info("Using environment module", "module", profile.Config.Env["RSTUDIO_R_MODULE"], "module_script", profile.Config.Env["RSTUDIO_R_MODULE_SCRIPT"])
	}

	var code int
	if options.UserDefinedAuditDetails || options.EnvironmentAuditDetails {
		var auditedJobId = os.Getenv("PWB_AUDITED_JOB_ID")

		tempDir, err := os.MkdirTemp("", "audit")
		if err != nil {
			return -1, err
		}
		defer func() {
			err = os.RemoveAll(tempDir)
			if err != nil {
				lgr.Error("Error removing temporary directory", "error", err.Error())
			}
		}()

		auditor, err := NewAuditor(tempDir, lgr, profile)
		if err != nil {
			return -1, err
		}

		// Summarize the environment if requested
		var envSummary *EnvironmentSummary = nil
		if options.EnvironmentAuditDetails {
			envSummary, err = auditor.SummarizeEnvironment()
			if err != nil {
				return -1, err
			}
		}

		// provide the path to the user defined audit details directory
		var userAuditDetailsPath = ""
		if options.UserDefinedAuditDetails {
			userAuditDetailsPath = tempDir + "/user_defined"
			err = os.Mkdir(userAuditDetailsPath, 0755)
			if err != nil {
				return -1, err
			}
			profile.Config.Env["AUDIT_DETAILS_PATH"] = userAuditDetailsPath
		}

		code = RunAdhocJob(context.Background(), lgr, options, profile, os.Stdout, os.Stderr, os.Environ())

		err = auditor.SendAuditDetails(auditedJobId, envSummary, userAuditDetailsPath)
		if err != nil {
			return -1, err
		}
	} else {
		code = RunAdhocJob(context.Background(), lgr, options, profile, os.Stdout, os.Stderr, os.Environ())
	}

	return code, nil
}

func StartRserverLauncher(lgr *slog.Logger, input []byte) {
	var si sysinfo.SysInfo
	si.GetSysInfo()
	lgr.Debug("System info:", "os", si.OS.Name, "vendor", si.OS.Vendor, "version", si.OS.Version, "release", si.OS.Release)

	vendor := si.OS.Vendor
	version := strings.Split(si.OS.Version, ".")[0]
	platform := fmt.Sprintf("%s%s", vendor, version)
	lgr.Debug("Platform detected", "platform", platform)
	platform = FindCompatiblePlatform(platform, vendor, version)

	// Check if the platform directory exists
	if _, err := os.Stat(fmt.Sprintf("/usr/lib/rstudio-server/bin/%s", platform)); os.IsNotExist(err) {
		lgr.Error("Platform directory not found", "path", fmt.Sprintf("/usr/lib/rstudio-server/bin/%s", platform))
		os.Exit(1)
	}

	files, err := os.ReadDir(fmt.Sprintf("/usr/lib/rstudio-server/bin/%s", platform))
	if err != nil {
		lgr.Error("Error reading platform directory", "error", err.Error(), "path", fmt.Sprintf("/usr/lib/rstudio-server/bin/%s", platform))
		os.Exit(1)
	}

	for _, file := range files {
		lgr.Debug("Linking from %s platform", "file", file.Name())
		// First remove the existing file if it exists
		err := os.Remove(filepath.Clean(fmt.Sprintf("/usr/lib/rstudio-server/bin/%s", file.Name())))
		if err != nil {
			e, ok := err.(*os.PathError)
			if !ok || e.Err != syscall.ENOENT {
				lgr.Error("Error removing file", "error", err.Error())
				os.Exit(1)
			}
		}
		// Try to create a hard link to the file
		err = os.Link(fmt.Sprintf("/usr/lib/rstudio-server/bin/%s/%s", platform, file.Name()), fmt.Sprintf("/usr/lib/rstudio-server/bin/%s", file.Name()))
		if err != nil {
			lgr.Warn("Error linking file. Copying file instead.", "error", err.Error())
			// If hard link fails, copy the file instead
			err = CopyFile(fmt.Sprintf("/usr/lib/rstudio-server/bin/%s/%s", platform, file.Name()), fmt.Sprintf("/usr/lib/rstudio-server/bin/%s", file.Name()))
			if err != nil {
				lgr.Error("Error copying file", "error", err.Error())
				os.Exit(1)
			}
		}
	}

	cmd_path := "/usr/lib/rstudio-server/bin/rserver-launcher"

	if _, err := os.Stat(cmd_path); os.IsNotExist(err) {
		lgr.Error("rserver-launcher not found", "path", cmd_path)
		os.Exit(1)
	}

	// run cmd with same stdin and environment as this process
	cmd := exec.Command(cmd_path, os.Args[1:]...)
	cmd.Stdout = os.Stdout
	cmd.Stderr = os.Stderr
	cmd.Stdin = bytes.NewReader(input)
	cmd.Env = os.Environ()

	lgr.Debug("Running rserver-launcher", "path", cmd_path)

	err, code := RunChildCmd(context.Background(), lgr, cmd, time.Second*30)
	if err != nil {
		lgr.Error("Error running job process", "error", err.Error())
	}
	os.Exit(code)
}

func FindCompatiblePlatform(platform string, vendor string, version string) string {

	if platform == "ubuntu20" || platform == "debian11" {
		return "focal"
	} else if platform == "ubuntu22" || platform == "debian12" {
		return "jammy"
	} else if platform == "ubuntu24" || platform == "debian13" {
		return "noble"
	} else if vendor == "sles" {
		return fmt.Sprintf("sles%s", version)
		// opensuse could be leap or tumbleweed
	} else if strings.Contains(vendor, "opensuse") {
		return fmt.Sprintf("opensuse%s", version)
	} else if vendor == "centos" {
		return fmt.Sprintf("rhel%s", version)
	} else if vendor == "almalinux" {
		return fmt.Sprintf("rhel%s", version)
	} else if vendor == "rocky" {
		return fmt.Sprintf("rhel%s", version)
	}

	return platform
}

func CopyFile(s1, s2 string) error {
	in, err := os.Open(filepath.Clean(s1))
	if err != nil {
		return err
	}
	defer in.Close()

	out, err := os.Create(s2)
	if err != nil {
		return err
	}
	defer out.Close()

	_, err = io.Copy(out, in)
	return err
}

func RunAdhocJob(ctx context.Context, lgr *slog.Logger, options *Options, profile *LaunchProfile, stdout io.Writer, stderr io.Writer, environ []string) int {
	// Catch SIGINT/SIGTERM so that we can propagate them to the child
	// process.
	ctx, stop := signal.NotifyContext(ctx, os.Interrupt, syscall.SIGTERM)
	defer stop()

	lgr.Debug("Initializing job " + profile.Context.SessionID())

	client, err := rpc.DefaultClient()
	if err != nil {
		lgr.Error("Error initializing RPC client", "error", err.Error())
		return 1
	}

	// Handle environment forwarding and other overrides early, that way
	// environment variable expansion is reliable later.
	if options.ForwardEnv {
		profile.ForwardEnv(environ)
	}

	mgr, err := NewCredentialManager(options)
	if err != nil {
		lgr.Error("Error starting credential manager", "error",
			err.Error())
		return 1
	}
	mgr.InjectVars(&profile.Config)
	if err := mgr.Start(ctx, lgr, client, time.Minute*5); err != nil {
		lgr.Error("Error starting credential manager", "error",
			err.Error())
		return 1
	}

	cmd := profile.AdhocJobCommand(lgr, options.WorkingDir)
	cmd.Stdout, cmd.Stderr = stdout, stderr
	err, code := RunChildCmd(ctx, lgr, cmd, time.Second*30)
	if err != nil {
		lgr.Error("Error running job process", "error", err.Error())
	}
	return code
}

func RunChildCmd(ctx context.Context, lgr *slog.Logger, cmd *exec.Cmd, grace time.Duration) (error, int) {
	if err := cmd.Start(); err != nil {
		// Some sort of invocation issue.
		return fmt.Errorf("failed to start process: %w", err), 1
	}
	// Wait for the process to finish, or send it SIGTERM if this process is
	// itself interrupted/terminated. We wait up to the grace period for the
	// child to exit after SIGTERM before sending it SIGKILL.
	done := make(chan struct{})
	go func() {
		select {
		case <-ctx.Done():
			lgr.Debug("Propagating SIGTERM to job process")
			cmd.Process.Signal(syscall.SIGTERM)
			select {
			case <-time.After(grace):
				lgr.Debug("Sending SIGKILL to job process")
				cmd.Process.Kill()
			case <-done:
			}
		case <-done:
		}
	}()
	lgr.Debug("Job process started", "cmd", strings.Join(cmd.Args, " "),
		"pid", cmd.Process.Pid)
	err := cmd.Wait()
	if err == nil {
		// Clean exit.
		close(done)
		lgr.Debug("Job process finished", "code", 0)
		return nil, 0
	}
	eErr, ok := err.(*exec.ExitError)
	if !ok {
		// Some sort of invocation issue.
		return fmt.Errorf("failed to run process: %w", err), 1
	}
	close(done)
	// Check if we've been terminated by a signal.
	if eErr.ExitCode() == -1 {
		if ws, ok := cmd.ProcessState.Sys().(syscall.WaitStatus); ok {
			sig := ws.Signal()
			switch sig {
			case syscall.SIGTERM:
				lgr.Debug("Job process terminated by SIGTERM")
			case syscall.SIGKILL:
				lgr.Debug("Job process terminated by SIGKILL")
			default:
				lgr.Debug("Job process terminated by signal",
					"signal", int(sig))
			}
			return nil, 128 + int(sig)
		}
	}
	lgr.Debug("Job process finished with error", "code", eErr.ExitCode())
	return nil, eErr.ExitCode()
}
