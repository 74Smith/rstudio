package main

import (
	"flag"
	"io"
	"log/slog"
	"path"
)

// Command-line options.
type Options struct {
	ForwardEnv              numericBool
	AWSRoleARN              string
	AWSRoleSessionName      string
	DatabricksInstance      string
	SnowflakeAccount        string
	SnowflakeRole           string
	RuntimeDir              string
	WorkingDir              string
	EnvironmentAuditDetails bool
	UserDefinedAuditDetails bool
	LogLevel                slog.Level
}

// ParseOptions yields the options passed via the given command-line arguments
// and session context.
func ParseOptions(args []string, errorHandling flag.ErrorHandling, c *SessionContext) (*Options, error) {
	out := &Options{}
	f := flag.NewFlagSet(args[0], errorHandling)
	if errorHandling == flag.ContinueOnError {
		// Silence automatic usage output during tests.
		f.SetOutput(io.Discard)
	}
	out.AddFlags(f)
	if err := f.Parse(args[1:]); err != nil {
		return nil, err
	}
	if out.RuntimeDir == "" {
		out.RuntimeDir = path.Join("/tmp", c.Username, "posit-workbench",
			c.SessionID())
	}
	return out, nil
}

func (o *Options) AddFlags(f *flag.FlagSet) {
	// Flags that have rserver-launcher equivalents.
	f.TextVar(&o.ForwardEnv, "forward-environment", numericBool(false),
		"Whether or not to forward environment variables when launching the session")
	f.StringVar(&o.AWSRoleARN, "aws-role-arn", "",
		"The AWS role ARN to assume for the session, if any")
	f.StringVar(&o.AWSRoleSessionName, "aws-role-session-name", "",
		"The AWS role session name to assume for the session, if any")
	f.StringVar(&o.DatabricksInstance, "databricks-instance", "",
		"The Databricks Workspace URL to use for the session, if any")
	f.StringVar(&o.SnowflakeAccount, "snowflake-account", "",
		"The Snowflake account ID to use for the session, if any")
	f.StringVar(&o.SnowflakeRole, "snowflake-role", "",
		"The Snowflake role to use for the session, if any")
	f.StringVar(&o.RuntimeDir, "runtime-dir", "",
		"A path to a runtime directory for session data")
	// New flags.
	f.StringVar(&o.WorkingDir, "working-dir", "~",
		"Working directory for the session or job")
	f.TextVar(&o.LogLevel, "log-level", slog.LevelInfo, "Logging level")
	// Capture session info.
	f.BoolVar(&o.EnvironmentAuditDetails, "audit-details-environment", false, "Capture audit details about the jobs environment")
	f.BoolVar(&o.UserDefinedAuditDetails, "audit-details-user-defined", false, "Capture user defined audit details")
	// Unused flags, for compatibility.
	f.Int("rserver-tcp-port", 8787, "For compatibility; ignored")
	f.String("rserver-address", "", "For compatibility; ignored")
	f.Int("rserver-verify-ssl-certs", 1, "For compatibility; ignored")
	f.Int("rserver-connection-timeout", 10, "For compatibility; ignored")
	f.String("server-user", "", "For compatibility; ignored")
	f.String("pam-profile", "", "For compatibility; ignored")
	f.Int("pam-sessions-close", 0, "For compatibility; ignored")
	f.Int("pam-sessions-enabled", 0, "For compatibility; ignored")
	f.Int("pam-sessions-require-password-prompt", 1, "For compatibility; ignored")
	f.String("server-shared-storage-path", "", "For compatibility; ignored")
	f.Int("server-project-sharing", 0, "For compatibility; ignored")
	f.Bool("stdin", true, "For compatibility; ignored")
	f.Bool("log-stderr", true, "For compatibility; ignored")
	f.Int("create-container-user", 0, "For compatibility; ignored")
	f.Int("container-user-uid", 0, "For compatibility; ignored")
	f.Int("container-user-gid", 0, "For compatibility; ignored")
	f.String("container-user-groups", "", "For compatibility; ignored")
	f.String("container-user-home-dir", "", "For compatibility; ignored")
	f.String("container-user-shell", "", "For compatibility; ignored")
	f.Int("session-use-file-storage", 1, "For compatibility; ignored")
	f.String("exec-path", "", "For compatibility; ignored")
}

// Wraps a boolean to handle Workbench's encoding of certain boolean flags as a
// literal '1' (which is otherwise incompatible with the flag package).
type numericBool bool

func (b numericBool) MarshalText() ([]byte, error) {
	if b {
		return []byte{'1'}, nil
	}
	return []byte{'0'}, nil
}
func (b *numericBool) UnmarshalText(data []byte) error {
	if len(data) == 1 && data[0] == '1' {
		*b = true
		return nil
	}
	*b = false
	return nil
}
