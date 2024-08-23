package main

import (
	"context"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"strings"
	"testing"
	"testing/iotest"
	"time"

	"github.com/google/go-cmp/cmp"

	"github.com/rstudio/rstudio-pro/src/go/rpc"
	"github.com/rstudio/rstudio-pro/src/go/rpc/rpctest"
)

func TestReadAttributes(t *testing.T) {
	_, err := ReadAttributes(iotest.ErrReader(errors.New("bad reader")),
		io.Discard)
	if err == nil {
		t.Fatalf("expected error, got none")
	}
	if !strings.Contains(err.Error(), "failed to parse") {
		t.Fatalf("unexpected error: %v", err)
	}
	// This is the example from Git's man page.
	input := `protocol=https
host=example.com
path=foo.git
`
	expected := map[string]string{
		AttrProto: "https",
		AttrHost:  "example.com",
		AttrPath:  "foo.git",
	}
	parsed, err := ReadAttributes(strings.NewReader(input), io.Discard)
	if err != nil {
		t.Fatalf("unexpected error: %v", err)
	}
	if d := cmp.Diff(expected, parsed); d != "" {
		t.Errorf("(-want +got):\n%s", d)
	}
}

func TestReadNonPipe(t *testing.T) {
	f, err := os.CreateTemp("", t.Name()+".in")
	if err != nil {
		t.Fatalf("failed to mktemp: %v", err)
	}
	defer f.Close()
	defer os.Remove(f.Name())
	_, err = ReadAttributes(f, io.Discard)
	if err == nil {
		t.Fatalf("expected error, got none")
	}
	expected := "stdin is not a pipe"
	if d := cmp.Diff(expected, err.Error()); d != "" {
		t.Errorf("(-want +got):\n%s", d)
	}
}

func TestWriteAttributes(t *testing.T) {
	input := map[string]string{
		AttrUsername: "test",
		AttrPassword: "test",
		AttrExpiry:   "1721507176",
		"zzz":        "passed through",
	}
	expected := `password=test
password_expiry_utc=1721507176
username=test
zzz=passed through
`
	buf := strings.Builder{}
	if err := WriteAttributes(&buf, input, io.Discard); err != nil {
		t.Fatalf("unexpected error: %v", err)
	}
	if d := cmp.Diff(expected, buf.String()); d != "" {
		t.Errorf("(-want +got):\n%s", d)
	}
}

func TestGetCredential(t *testing.T) {
	expiry := time.Now().UTC().Add(time.Second * 600)
	clientFound, closeFound := rpctest.NewStub(func(w http.ResponseWriter, r *rpc.Request) {
		w.Header().Add("content-type", "application/json")
		switch r.Method {
		case "/delegated_azure_token":
			w.Write([]byte(`{
"result": false,
"token": {
  "access_token": "test"
}
}`))
		case "/oauth_token":
			w.Write([]byte(fmt.Sprintf(
				`{"access_token":"test","expiry":"%s"}`,
				expiry.Format(time.RFC3339))))
		default:
			w.WriteHeader(400)
		}
	})
	defer closeFound()
	clientErrored, closeErrored := rpctest.NewStub(func(w http.ResponseWriter, r *rpc.Request) {
		w.Header().Add("content-type", "application/json")
		switch r.Method {
		case "/delegated_azure_token":
			w.Write([]byte(`{
"result": false,
"oauth2_error": {
  "error": "invalid_grant",
  "error_description": "AADSTS65001: The user or administrator has not consented to use the application with ID '499b84ac-1321-427f-aa17-267ca6975798' named 'workbench'. Send an interactive authorization request for this user and resource. Trace ID: 14191ef5-a6ba-45db-a573-1c938f981100 Correlation ID: c03ea2b2-27af-47fb-a559-0c1e27bcb0d6 Timestamp: 2024-08-21 02:34:34Z"
}
}`))
		default:
			w.WriteHeader(400)
		}
	})
	defer closeErrored()
	clientExpired, closeExpired := rpctest.NewStub(func(w http.ResponseWriter, r *rpc.Request) {
		w.Header().Add("content-type", "application/json")
		switch r.Method {
		case "/oauth_token":
			w.Write([]byte(`{"access_token":"test","expiry":"2024-07-20T20:26:16Z"}`))
		default:
			w.WriteHeader(400)
		}
	})
	defer closeExpired()
	clientMissing, closeMissing := rpctest.NewStub(func(w http.ResponseWriter, r *rpc.Request) {
		w.Header().Add("content-type", "application/json")
		switch r.Method {
		case "/delegated_azure_token":
			w.Write([]byte(`{
"result": false,
"detail": "Workbench is not configured to use Entra ID for sign-in."
}`))
		case "/oauth_token":
			w.Write([]byte(`{"result":false}`))
		default:
			w.WriteHeader(400)
		}
	})
	defer closeMissing()
	tests := []struct {
		Name   string
		Input  map[string]string
		Client *rpc.Client
		Output map[string]string
	}{
		{
			Name: "NoAzureDelegatedCredentials",
			Input: map[string]string{
				AttrProto:    "https",
				AttrHost:     "dev.azure.com",
				AttrPath:     "test/testproject/_git/testproject",
				AttrUsername: "test",
			},
			Client: clientMissing,
		},
		{
			Name: "NoAzureDelegatedCredentialsGrant",
			Input: map[string]string{
				AttrProto:    "https",
				AttrHost:     "dev.azure.com",
				AttrPath:     "test/testproject/_git/testproject",
				AttrUsername: "test",
			},
			Client: clientErrored,
		},
		{
			Name: "AzureDevOps",
			Input: map[string]string{
				AttrProto:    "https",
				AttrHost:     "dev.azure.com",
				AttrPath:     "test/testproject/_git/testproject",
				AttrUsername: "test",
			},
			Client: clientFound,
			Output: map[string]string{
				AttrUsername: "test",
				AttrPassword: "test",
				AttrExpiry:   fmt.Sprintf("%d", time.Now().UTC().Unix()),
			},
		},
		{
			Name: "NoOAuthToken",
			Input: map[string]string{
				AttrProto: "https",
				AttrHost:  "github.com",
				AttrPath:  "rstudio/rstudio.git",
			},
			Client: clientMissing,
		},
		{
			Name: "ExpiredToken",
			Input: map[string]string{
				AttrProto: "https",
				AttrHost:  "github.com",
				AttrPath:  "rstudio/rstudio.git",
			},
			Client: clientExpired,
		},
		{
			Name: "GitHub",
			Input: map[string]string{
				AttrProto: "https",
				AttrHost:  "github.com",
				AttrPath:  "rstudio/rstudio.git",
			},
			Client: clientFound,
			Output: map[string]string{
				AttrUsername: "oauth2",
				AttrPassword: "test",
				AttrExpiry:   fmt.Sprintf("%d", expiry.Unix()),
			},
		},
		{
			Name: "GitLab",
			Input: map[string]string{
				AttrProto: "https",
				AttrHost:  "gitlab.com",
			},
			Client: clientFound,
			Output: map[string]string{
				AttrUsername: "oauth2",
				AttrPassword: "test",
				AttrExpiry:   fmt.Sprintf("%d", expiry.Unix()),
			},
		},
		{
			Name: "BitBucketCloud",
			Input: map[string]string{
				AttrProto: "https",
				AttrHost:  "bitbucket.org",
			},
			Client: clientFound,
			Output: map[string]string{
				AttrUsername: "x-token-auth",
				AttrPassword: "test",
				AttrExpiry:   fmt.Sprintf("%d", expiry.Unix()),
			},
		},
	}
	for _, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			output, err := GetCredential(context.TODO(), tc.Input,
				tc.Client, io.Discard)
			if err != nil {
				t.Fatalf("test %s: unexpected error: %v",
					tc.Name, err)
			}
			if d := cmp.Diff(tc.Output, output); d != "" {
				t.Errorf("test %s: (-want +got):\n%s", tc.Name, d)
			}
		})
	}
}
