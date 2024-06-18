// Package slogger provides an [slog.Logger] that writes Workbench-style logs.
package slogger

import (
	"context"
	"fmt"
	"io"
	"log/slog"
	"os"
	"path"
	"strings"
)

// NewDefault returns an [slog.Logger] that writes Workbench-style logs to
// standard error under the name of the current process.
func NewDefault(level slog.Level) *slog.Logger {
	return New(path.Base(os.Args[0]), os.Stderr, level)
}

// New returns an [slog.Logger] with a handler that writes Workbench-style logs.
func New(programID string, sink io.Writer, level slog.Level) *slog.Logger {
	handler := &workbenchHandler{
		sink:      sink,
		level:     level,
		programID: programID,
		attrs:     []slog.Attr{},
		groups:    []string{},
	}
	return slog.New(handler)
}

// workbenchHandler is a [slog.Handler] that writes Workbench-style logs.
type workbenchHandler struct {
	sink      io.Writer
	level     slog.Level
	programID string
	attrs     []slog.Attr
	groups    []string
}

// Enabled returns true if a message at a [slog.Level] would be logged.
func (h *workbenchHandler) Enabled(_ context.Context, level slog.Level) bool {
	return level >= h.level
}

// Handle handles a [slog.Record].
func (h *workbenchHandler) Handle(_ context.Context, r slog.Record) error {
	group := strings.Join(append(h.groups, ""), ".")
	var props []string
	for _, attr := range h.attrs {
		formatted := formatAttr(group, attr)
		if formatted != "" {
			props = append(props, formatted)
		}
	}
	r.Attrs(func(attr slog.Attr) bool {
		formatted := formatAttr(group, attr)
		if formatted != "" {
			props = append(props, formatted)
		}
		return true
	})
	propStr := ""
	if len(props) != 0 {
		propStr = " [" + strings.Join(props, ", ") + "]"
	}
	_, err := fmt.Fprintf(h.sink, "%s [%s] %s %s%s\n",
		r.Time.Format(timestampFormat), h.programID,
		r.Level.String(), r.Message, propStr)
	return err
}

// Level returns the current [slog.Level].
func (h *workbenchHandler) Level() slog.Level {
	return h.level
}

// WithAttrs returns a new [workbenchHandler] with additional attributes.
func (h *workbenchHandler) WithAttrs(attrs []slog.Attr) slog.Handler {
	return &workbenchHandler{
		sink:      h.sink,
		level:     h.level,
		programID: h.programID,
		attrs:     append(h.attrs, attrs...),
		groups:    h.groups,
	}
}

// WithGroup returns a new [workbenchHandler] with an additional group.
func (h *workbenchHandler) WithGroup(name string) slog.Handler {
	return &workbenchHandler{
		sink:      h.sink,
		level:     h.level,
		programID: h.programID,
		attrs:     h.attrs,
		groups:    append(h.groups, name),
	}
}

func formatAttr(group string, attr slog.Attr) string {
	prefix := group + attr.Key + ": "
	value := attr.Value.Resolve()
	switch value.Kind() {
	case slog.KindBool:
		if value.Bool() {
			return prefix + "true"
		}
		return prefix + "false"
	case slog.KindString, slog.KindFloat64, slog.KindInt64, slog.KindUint64:
		return prefix + value.String()
	case slog.KindAny:
		if err, ok := value.Any().(error); ok {
			return prefix + err.Error()
		}
		fallthrough
	default:
		return ""
	}
}

const timestampFormat = "2006-01-02T15:04:05.000000Z"
