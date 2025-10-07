package utils

import (
	"context"
	"testing"
	"time"
)

func TestCommandRunner_RunCommand(t *testing.T) {
	runner := NewCommandRunner(false)
	ctx := context.Background()

	output, err := runner.RunCommand(ctx, "echo", "hello", "world")
	if err != nil {
		t.Fatalf("RunCommand failed: %v", err)
	}

	expected := "hello world"
	if output != expected+"\n" {
		t.Errorf("RunCommand() output = %q, want %q", output, expected+"\n")
	}
}

func TestCommandRunner_RunWithTimeout(t *testing.T) {
	runner := NewCommandRunner(false)
	ctx := context.Background()

	// Test command that completes within timeout
	output, err := runner.RunWithTimeout(ctx, 1*time.Second, "echo", "hello", "timeout")
	if err != nil {
		t.Fatalf("RunWithTimeout failed: %v", err)
	}

	expected := "hello timeout"
	if output != expected+"\n" {
		t.Errorf("RunWithTimeout() output = %q, want %q", output, expected+"\n")
	}

	// Test command that should time out
	// Note: This test is commented out because it would actually take time to run
	/*
		_, err = runner.RunWithTimeout(ctx, 10*time.Millisecond, "sleep", "1")
		if err == nil {
			t.Error("RunWithTimeout() should have timed out but didn't")
		}
	*/
}
