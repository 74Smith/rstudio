package main

import (
	"context"
	"flag"
	"fmt"
	"io"
	"log/slog"
	"os"
	"os/exec"
	"os/signal"
	"strings"
	"syscall"
	"time"

	"github.com/rstudio/rstudio-pro/src/go/rpc"
	"github.com/rstudio/rstudio-pro/src/go/slogger"
	"github.com/zcalusic/sysinfo"
)

const (
	RSessionTag        = "rstudio-r-session"
	JupyterSessionTag  = "rstudio-jupyter-session"
	VSCodeSessionTag   = "rstudio-vscode-session"
	PositronSessionTag = "rstudio-positron-session"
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

	// See LauncherConstansts.hpp and ServerJobLauncher.cpp
	lgr.Debug("Session: ", "type", os.Getenv("PWB_SESSION_TYPE"))
	switch os.Getenv("PWB_SESSION_TYPE") {
	// Empty indicates this is an adhoc job.
	case "":
		StartAdhocJob(lgr, options, profile)
	case RSessionTag:
		fallthrough
	case JupyterSessionTag:
		fallthrough
	case VSCodeSessionTag:
		fallthrough
	case PositronSessionTag:
		StartRserverLauncher(lgr, input)
	}
}

func StartAdhocJob(lgr *slog.Logger, options *Options, profile *LaunchProfile) {
	os.Exit(Run(context.Background(), lgr, options, profile, os.Stdout,
		os.Stderr, os.Environ()))
}

func StartRserverLauncher(lgr *slog.Logger, input []byte) {
	var si sysinfo.SysInfo
	si.GetSysInfo()
	lgr.Debug("System info:", "os", si.OS.Name, "vendor", si.OS.Vendor, "version", si.OS.Version, "release", si.OS.Release)

	vendor := si.OS.Vendor
	version := strings.Split(si.OS.Version, ".")[0]
	platform := fmt.Sprintf("%s%s", vendor, version)

	// search for the correct rserver-launcher path /usr/lib/rstudio-server/bin/{platform}/rserver-launcher
	cmd_path := fmt.Sprintf("/usr/lib/rstudio-server/bin/%s/rserver-launcher", platform)

	if _, err := os.Stat(cmd_path); os.IsNotExist(err) {
		lgr.Error("rserver-launcher not found", "path", cmd_path)
		os.Exit(1)
	}

	// run cmd with same stdin and environment as this process
	cmd := exec.Command(cmd_path, os.Args[1:]...)
	cmd.Stdout = os.Stdout
	cmd.Stderr = os.Stderr
	cmd.Env = os.Environ()

	lgr.Debug("Running rserver-launcher", "path", cmd_path)

	err, code := RunChildCmd(context.Background(), lgr, cmd, time.Second*30, input)
	if err != nil {
		lgr.Error("Error running job process", "error", err.Error())
	}
	os.Exit(code)
}

func Run(ctx context.Context, lgr *slog.Logger, options *Options, profile *LaunchProfile, stdout io.Writer, stderr io.Writer, environ []string) int {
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

	cmd := profile.Command(options.WorkingDir)
	cmd.Stdout, cmd.Stderr = stdout, stderr
	err, code := RunChildCmd(ctx, lgr, cmd, time.Second*30, nil)
	if err != nil {
		lgr.Error("Error running job process", "error", err.Error())
	}
	return code
}

func RunChildCmd(ctx context.Context, lgr *slog.Logger, cmd *exec.Cmd, grace time.Duration, stdin []byte) (error, int) {
	var stdinPipe io.WriteCloser
	var err error
	if stdin != nil {
		stdinPipe, err = cmd.StdinPipe()
		if err != nil {
			return fmt.Errorf("failed to open stdin pipe: %w", err), 1
		}
	}

	if err := cmd.Start(); err != nil {
		// Some sort of invocation issue.
		return fmt.Errorf("failed to start process: %w", err), 1
	}

	if stdinPipe != nil {
		if _, err := stdinPipe.Write(stdin); err != nil {
			return fmt.Errorf("failed to write to stdin: %w", err), 1
		}
		if err := stdinPipe.Close(); err != nil {
			return fmt.Errorf("failed to close stdin: %w", err), 1
		}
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
	err = cmd.Wait()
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
