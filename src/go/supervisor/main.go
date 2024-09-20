package main

import (
	"context"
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

func main() {
	// profile, err := ReadLaunchProfile(os.Stdin, os.Getenv)
	// if err != nil {
	// 	// Emulate rserver-launcher's error message for this scenario.
	// 	fmt.Fprintf(os.Stderr, "Unable to parse input: %v\n", err)
	// 	os.Exit(1)
	// }
	// options, _ := ParseOptions(os.Args, flag.ExitOnError, &profile.Context)
	lgr := slogger.NewDefault(slog.LevelDebug)
	slog.SetDefault(lgr)

	var si sysinfo.SysInfo
	si.GetSysInfo()
	lgr.Info("System info", "sysinfo", si)

	vendor := si.OS.Vendor
	arch := si.OS.Architecture
	version := strings.Split(si.OS.Version, ".")[0]
	if vendor == "rhel" {
		vendor = fmt.Sprintf("%s%s", vendor, version)
	}

	// search for the correct rserver-launcher path /usr/lib/rstudio-server/bin/{vendor}-{arch}/rserver-launcher
	// lowercase, might be amd64 or x86_64

	cmd_path := fmt.Sprintf("/usr/lib/rstudio-server/bin/%s-%s/rserver-launcher", vendor, arch)
	if _, err := os.Stat(cmd_path); os.IsNotExist(err) {
		if arch == "amd64" {
			cmd_path = fmt.Sprintf("/usr/lib/rstudio-server/bin/%s-x86_64/rserver-launcher", vendor)
		} else {
			cmd_path = fmt.Sprintf("/usr/lib/rstudio-server/bin/%s-amd64/rserver-launcher", vendor)
		}
	}

	if _, err := os.Stat(cmd_path); os.IsNotExist(err) {
		lgr.Error("rserver-launcher not found", "path", cmd_path)
		os.Exit(1)
	}

	// run cmd with same stdin and environment as this process
	cmd := exec.Command(cmd_path, os.Args[1:]...)
	cmd.Stdin = os.Stdin
	cmd.Stdout = os.Stdout
	cmd.Stderr = os.Stderr
	cmd.Env = os.Environ()

	// lgr.Info("Running job process", "cmd", os.Stdin)

	err, code := RunChildCmd(context.Background(), lgr, cmd, time.Second*30)
	if err != nil {
		lgr.Error("Error running job process", "error", err.Error())
	}
	os.Exit(code)

	// os.Exit(Run(context.Background(), lgr, options, profile, os.Stdout,
	// 	os.Stderr, os.Environ()))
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
