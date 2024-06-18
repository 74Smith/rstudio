package main

import (
	"flag"
	"strings"
	"testing"

	"github.com/google/go-cmp/cmp"
)

func TestParseOptions(t *testing.T) {
	ctx := &SessionContext{
		ID:        "0cc58a30",
		ProjectID: ProjectNone,
		Username:  "test",
		UserID:    1000,
	}
	tests := []struct {
		Name     string
		Args     []string
		Expected *Options
	}{
		{
			Name: "Empty",
			Args: []string{"progname"},
			Expected: &Options{
				RuntimeDir: "/tmp/test/posit-workbench/0cc58a30d5de8cfc78a31",
				WorkingDir: "~",
			},
		},
		{
			Name: "BooleanStyle",
			Args: []string{
				"progname",
				"--forward-environment", "1",
				"--rserver-verify-ssl-certs", "0",
			},
			Expected: &Options{
				ForwardEnv: true,
				RuntimeDir: "/tmp/test/posit-workbench/0cc58a30d5de8cfc78a31",
				WorkingDir: "~",
			},
		},
		{
			Name: "Compatibility",
			Args: []string{
				"rserver-launcher",
				"--server-user", "rstudio-server",
				"--server-project-sharing", "1",
				"--server-shared-storage-path", "/var/lib/rstudio-server/shared-storage",
				"--pam-sessions-enabled", "1",
				"--pam-profile", "su",
				"--pam-sessions-close", "0",
				"--pam-sessions-require-password-prompt", "1",
				"--stdin",
				"--rserver-address", "http://localhost:8787",
				"--rserver-tcp-port", "8787",
				"--rserver-verify-ssl-certs", "1",
				"--rserver-connection-timeout", "10",
				"--session-use-file-storage", "1",
				"--log-stderr",
				"--aws-role-session-name", "admin@testrsc.com",
				"--aws-role-arn", "arn:aws:iam::637485797898:role/azure-federation-test",
				"--runtime-dir", "/tmp/test/posit-workbench",
			},
			Expected: &Options{
				ForwardEnv:         false,
				AWSRoleARN:         "arn:aws:iam::637485797898:role/azure-federation-test",
				AWSRoleSessionName: "admin@testrsc.com",
				RuntimeDir:         "/tmp/test/posit-workbench",
				WorkingDir:         "~",
			},
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			parsed, err := ParseOptions(tc.Args,
				flag.ContinueOnError, ctx)
			if err != nil {
				t.Fatalf("unexpected error: %v", err)
			}
			if d := cmp.Diff(tc.Expected, parsed); d != "" {
				t.Errorf("test %d: (-want +got):\n%s", i, d)
			}
		})
	}
}

func TestUnsupportedOptions(t *testing.T) {
	ctx := &SessionContext{
		ID:        "0cc58a30",
		ProjectID: ProjectNone,
		Username:  "test",
		UserID:    1000,
	}
	_, err := ParseOptions([]string{"progname", "--unknown"},
		flag.ContinueOnError, ctx)
	if err == nil {
		t.Fatalf("expected error, got none")
	}
	if !strings.Contains(err.Error(), "flag provided but not defined") {
		t.Fatalf("unexpected error: %v", err)
	}
}
