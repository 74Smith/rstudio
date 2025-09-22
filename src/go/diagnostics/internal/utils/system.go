package utils

import (
	"bytes"
	"context"
	"errors"
	"fmt"
	"os/exec"
	"time"
)

// CommandRunner provides utility functions for running system commands
type CommandRunner struct {
	// Whether to include verbose output
	verbose bool
}

// NewCommandRunner creates a new command runner
func NewCommandRunner(verbose bool) *CommandRunner {
	return &CommandRunner{
		verbose: verbose,
	}
}

// RunCommand executes a command and returns its output
func (r *CommandRunner) RunCommand(ctx context.Context, command string, args ...string) (string, error) {
	cmd := exec.CommandContext(ctx, command, args...)
	var stdout, stderr bytes.Buffer
	cmd.Stdout = &stdout
	cmd.Stderr = &stderr

	err := cmd.Run()

	// Combine stdout and stderr
	output := stdout.String()
	if stderr.Len() > 0 {
		if output != "" {
			output += "\n"
		}
		output += stderr.String()
	}

	return output, err
}

// RunWithTimeout runs a command with a timeout
func (r *CommandRunner) RunWithTimeout(ctx context.Context, timeout time.Duration, command string, args ...string) (string, error) {
	// Create a context with timeout
	timeoutCtx, cancel := context.WithTimeout(ctx, timeout)
	defer cancel()

	// Create the command
	cmd := exec.CommandContext(timeoutCtx, command, args...)
	var stdout, stderr bytes.Buffer
	cmd.Stdout = &stdout
	cmd.Stderr = &stderr

	err := cmd.Run()

	// Check if the command timed out
	if errors.Is(ctx.Err(), context.DeadlineExceeded) {
		return "", fmt.Errorf("command timed out: %s %v", command, args)
	}

	// Combine stdout and stderr
	output := stdout.String()
	if stderr.Len() > 0 {
		if output != "" {
			output += "\n"
		}
		output += stderr.String()
	}

	return output, err
}
