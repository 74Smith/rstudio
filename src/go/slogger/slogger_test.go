package slogger

import (
	"bytes"
	"fmt"
	"log/slog"
	"strings"
	"testing"
	"time"
)

func TestLogger(t *testing.T) {
	tests := []struct {
		Name string
		Fn   func(*slog.Logger)
		Want string
	}{
		{
			Name: "Basic",
			Fn: func(lgr *slog.Logger) {
				lgr.Info("test message")
			},
			Want: "[test] INFO test message",
		},
		{
			Name: "NoDebug",
			Fn: func(lgr *slog.Logger) {
				lgr.Debug("missing")
			},
			Want: "",
		},
		{
			Name: "BasicError",
			Fn: func(lgr *slog.Logger) {
				lgr.Error("error")
			},
			Want: "[test] ERROR error",
		},
		{
			Name: "EmptyAttrs",
			Fn: func(lgr *slog.Logger) {
				lgr = lgr.With()
				lgr.Info("test message")
			},
			Want: "[test] INFO test message",
		},
		{
			Name: "EmptyGroup",
			Fn: func(lgr *slog.Logger) {
				lgr = lgr.WithGroup("")
				lgr.Info("test message")
			},
			Want: "[test] INFO test message",
		},
		{
			Name: "Properties",
			Fn: func(lgr *slog.Logger) {
				lgr = lgr.With("method", "GET")
				lgr.Info("test message", "valid", true, "known",
					false, "count", 7, "pi", 3.14159)
			},
			Want: "[test] INFO test message [method: GET, valid: true, known: false, count: 7, pi: 3.14159]",
		},
		{
			Name: "ErrorValues",
			Fn: func(lgr *slog.Logger) {
				lgr.Error("Failed to open file", "error", fmt.Errorf("permission denied"))
			},
			// Note: this is slightly different than in C++, where
			// one would see something like
			//
			// > ERROR system error 3 (permission denied)
			//
			// but that's not really compatible with the slog
			// message + attributes system.
			Want: "[test] ERROR Failed to open file [error: permission denied]",
		},
		{
			Name: "PropertyGroups",
			Fn: func(lgr *slog.Logger) {
				lgr = lgr.WithGroup("http")
				lgr.Info("test message", "method", "GET", "path", "/Users")
			},
			Want: "[test] INFO test message [http.method: GET, http.path: /Users]",
		},
		{
			Name: "UnsupportedPropertyTypes",
			Fn: func(lgr *slog.Logger) {
				lgr.Info("test message", "ts", time.Now(), "nil", nil)
			},
			Want: "[test] INFO test message",
		},
	}
	for _, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			var buf bytes.Buffer
			tc.Fn(New("test", &buf, slog.LevelInfo))
			got := strings.TrimSpace(string(buf.Bytes()))
			// Skip the timestamp and only check the message itself.
			if !strings.HasSuffix(got, tc.Want) {
				t.Fatalf("want: '%s', got: '%s'", tc.Want, got)
			}
		})
	}
}
