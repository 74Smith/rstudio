package main

import (
	"bytes"
	"context"
	"errors"
	"io"
	"log/slog"
	"os"
	"os/exec"
	"syscall"
	"testing"
	"time"
)

var discardLogger = slog.New(slog.NewTextHandler(io.Discard, nil))

func TestRunCommand(t *testing.T) {
	cmd := exec.Command("echo", "-n", "hello")
	err, code := RunChildCmd(context.TODO(), discardLogger, cmd, time.Second)
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	if code != 0 {
		t.Errorf("expected exit code %v, got: %v", 0, code)
	}
}

func TestCommandError(t *testing.T) {
	cmd := exec.Command("false")
	err, code := RunChildCmd(context.TODO(), discardLogger, cmd, time.Second)
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	expected := 1
	if code != expected {
		t.Errorf("expected exit code %v, got: %v", expected, code)
	}
}

func TestBadCommand(t *testing.T) {
	cmd := exec.Command("doesnotexist")
	err, code := RunChildCmd(context.TODO(), discardLogger, cmd, time.Second)
	if err == nil {
		t.Fatalf("expected an error")
	}
	if !errors.Is(err, exec.ErrNotFound) {
		t.Fatalf("unexpected error: %v", err)
	}
	expected := 1
	if code != expected {
		t.Errorf("expected exit code %v, got: %v", expected, code)
	}
}

func TestSignalPropagation(t *testing.T) {
	ctx, cancel := context.WithCancel(context.TODO())
	cancel()
	cmd := exec.Command("sleep", "10s")
	err, code := RunChildCmd(ctx, discardLogger, cmd, time.Second)
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	expected := 128 + int(syscall.SIGTERM)
	if code != expected {
		t.Errorf("expected exit code %v, got: %v", expected, code)
	}
}

func TestGracePeriod(t *testing.T) {
	ctx, cancel := context.WithTimeout(context.TODO(), time.Millisecond*300)
	defer cancel()
	cmd := exec.Command("bash", "-c", `trap 'sleep 1s' SIGTERM exit; wait`)
	cmd.Stdout, cmd.Stderr = os.Stderr, os.Stderr
	err, code := RunChildCmd(ctx, discardLogger, cmd, time.Millisecond*300)
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	expected := 128 + int(syscall.SIGKILL)
	if code != expected {
		t.Errorf("expected exit code %v, got: %v", expected, code)
	}
}

func TestNoRPCRun(t *testing.T) {
	options := &Options{}
	profile := &LaunchProfile{}
	code := RunAdhocJob(context.TODO(), discardLogger, options, profile, nil, nil,
		nil)
	if code != 1 {
		t.Errorf("expected exit code %v, got: %v", 1, code)
	}
}

func TestNoRuntimeDirRun(t *testing.T) {
	t.Setenv("RS_SESSION_RPC_COOKIE", "authCookie")
	t.Setenv("RS_SERVER_ADDRESS", "http://localhost:8787")
	options := &Options{}
	profile := &LaunchProfile{}
	code := RunAdhocJob(context.TODO(), discardLogger, options, profile, nil, nil,
		nil)
	if code != 1 {
		t.Errorf("expected exit code %v, got: %v", 1, code)
	}
}

func TestBadRuntimeDirRun(t *testing.T) {
	t.Setenv("RS_SESSION_RPC_COOKIE", "authCookie")
	t.Setenv("RS_SERVER_ADDRESS", "http://localhost:31231")
	options := &Options{RuntimeDir: "/doesnotexist"}
	profile := &LaunchProfile{}
	code := RunAdhocJob(context.TODO(), discardLogger, options, profile, nil, nil,
		nil)
	if code != 1 {
		t.Errorf("expected exit code %v, got: %v", 1, code)
	}
}

func TestBasicRun(t *testing.T) {
	t.Setenv("RS_SESSION_RPC_COOKIE", "authCookie")
	t.Setenv("RS_SERVER_ADDRESS", "http://localhost:8787")
	options := &Options{
		ForwardEnv: true,
		RuntimeDir: t.TempDir(),
	}
	profile := &LaunchProfile{
		ExecutablePath: "echo",
		Config: ProcessConfig{
			Args: []string{"-n", "$MSG"},
		},
	}
	stdout := bytes.Buffer{}
	environ := []string{"MSG=hello"}
	code := RunAdhocJob(context.TODO(), discardLogger, options, profile, &stdout,
		nil, environ)
	if code != 0 {
		t.Errorf("expected exit code %v, got: %v", 0, code)
	}
	output := string(stdout.Bytes())
	if output != "hello" {
		t.Errorf("expected output 'hello', got: %s", output)
	}
}
