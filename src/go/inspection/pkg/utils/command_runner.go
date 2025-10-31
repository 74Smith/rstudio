package utils

import (
	"context"
	"os/exec"
)

// CommandRunner is an interface for executing external commands
type CommandRunner interface {
	// Run executes a command with context and returns its combined output
	Run(ctx context.Context, name string, args ...string) ([]byte, error)
}

// ExecCommandRunner is the default implementation of CommandRunner using exec.Command
type ExecCommandRunner struct{}

// Run executes a command with context and returns its combined output
func (cr *ExecCommandRunner) Run(ctx context.Context, name string, args ...string) ([]byte, error) {
	cmd := exec.CommandContext(ctx, name, args...)
	return cmd.CombinedOutput()
}

// NewExecCommandRunner creates a new ExecCommandRunner
func NewExecCommandRunner() *ExecCommandRunner {
	return &ExecCommandRunner{}
}
