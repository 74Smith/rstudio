package main

import (
	"context"
	"errors"
	"fmt"
	"io"
	"os"
	"path"
	"sort"
	"strings"
	"time"

	"github.com/rstudio/rstudio-pro/src/go/rpc"
)

func main() {
	// Abide by the existing Git debugging convention.
	trace := io.Discard
	if os.Getenv("GIT_TRACE") == "1" || os.Getenv("GIT_TRACE") == "true" {
		trace = os.Stderr
	}
	if len(os.Args) != 2 {
		fmt.Fprintf(os.Stderr, "USAGE: %s <action>\n", name)
		os.Exit(2)
	}
	if os.Args[1] != "get" {
		// We don't support the 'store' or 'erase' actions.
		return
	}
	// Note: Git doesn't check exit codes, so don't bother with them.
	input, err := ReadAttributes(os.Stdin, trace)
	if err != nil {
		fatalf(os.Stderr, "error parsing input: %v", err)
		return
	}
	client, err := rpc.DefaultClient()
	if errors.Is(err, rpc.ErrNoSessionCredentials) {
		tracef(trace, "not running in a Workbench session")
		return
	}
	if err != nil {
		fatalf(os.Stderr, "cannot initialize RPC client: %v", err)
		return
	}
	output, err := GetCredential(context.TODO(), input, client, trace)
	if output != nil {
		err = WriteAttributes(os.Stdout, output, trace)
	}
	if err != nil {
		fatalf(os.Stderr, "%v", err)
		return
	}
}

// GetCredential takes a set of git-credential input attributes and checks
// whether a Workbench-managed credential is available for them.
func GetCredential(ctx context.Context, input map[string]string, client *rpc.Client, trace io.Writer) (map[string]string, error) {
	if input[AttrHost] == "dev.azure.com" {
		// Special handling for Azure DevOps using delegated permissions
		// from Entra ID.
		return handleAzureDevOps(ctx, input, client, trace)
	}
	// Otherwise, check if we have an OAuth2 token of some kind for this
	// host.
	token, err := client.OAuthToken(ctx, "https://"+input[AttrHost], "")
	if err != nil {
		return nil, err
	}
	if token == nil {
		tracef(trace, "no OAuth token for %s", input[AttrHost])
		return nil, nil
	}
	if token.Expiry.Before(time.Now()) {
		// Git prior to version 2.40 does not support the
		// password_expiry_utc attribute, so we bail on expired tokens
		// here instead.
		tracef(trace, "OAuth token for %s is expired", input[AttrHost])
		return nil, nil
	}
	tracef(trace, "found OAuth token for %s", input[AttrHost])
	// GitLab requires that the username be "oauth2", BitBucket Cloud
	// requires "x-token-auth", and others -- including GitHub -- seem to
	// accept anything.
	username := "oauth2"
	if input[AttrHost] == "bitbucket.org" {
		username = "x-token-auth"
	}
	return map[string]string{
		AttrUsername: username,
		AttrPassword: token.AccessToken,
		AttrExpiry:   fmt.Sprintf("%d", token.Expiry.UTC().Unix()),
	}, nil
}

func handleAzureDevOps(ctx context.Context, attrs map[string]string, client *rpc.Client, trace io.Writer) (map[string]string, error) {
	token, err := client.DelegatedAzureToken(ctx, azureDevOpsAppID)
	if err != nil && strings.Contains(err.Error(), "OAuth failure") {
		tracef(trace, "can't get delegated credentials for Azure DevOps: %s",
			err.Error())
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	if token == nil {
		tracef(trace, "no delegated credentials for Azure DevOps")
		return nil, nil
	}
	tracef(trace, "found delegated credentials for Azure DevOps org \"%s\"",
		attrs[AttrUsername])
	return map[string]string{
		// For Azure DevOps, the username encodes an organisation and
		// must be present.
		AttrUsername: attrs[AttrUsername],
		AttrPassword: token.AccessToken,
		AttrExpiry:   fmt.Sprintf("%d", token.Expiry.Unix()),
	}, nil
}

// This is the global application ID for Azure DevOps, which is used to derive
// the correct user impersonation scope when requesting delegated credentials.
const azureDevOpsAppID = "499b84ac-1321-427f-aa17-267ca6975798"

// Common attributes from the "INPUT/OUTPUT" format understood by
// git-credential.
//
// See: https://git-scm.com/docs/git-credential#IOFMT
const (
	AttrProto    = "protocol"
	AttrHost     = "host"
	AttrPath     = "path"
	AttrUsername = "username"
	AttrPassword = "password"
	AttrExpiry   = "password_expiry_utc"
	AttrRefresh  = "oauth_refresh_token"
	AttrURL      = "url"
	AttrWWWAuth  = "wwwauth[]"
)

// ReadAttributes parses the git-credential "INPUT/OUTPUT" format from the given
// io.Reader (usually stdin) into a map of attributes.
//
// See: https://git-scm.com/docs/git-credential#IOFMT
func ReadAttributes(r io.Reader, trace io.Writer) (map[string]string, error) {
	// If we get passed os.Stdin, make sure it's open.
	if f, ok := r.(*os.File); ok {
		info, err := f.Stat()
		if err != nil {
			return nil, err
		}
		if info.Mode()&os.ModeNamedPipe == 0 {
			return nil, fmt.Errorf("stdin is not a pipe")
		}
	}
	buf, err := io.ReadAll(r)
	if err != nil {
		return nil, fmt.Errorf(
			"failed to parse git-credential I/O format: %w", err)
	}
	attrs := map[string]string{}
	for _, line := range strings.Split(string(buf), "\n") {
		parts := strings.SplitN(line, "=", 2)
		if len(parts) >= 2 {
			tracef(trace, "in: %s=%s", parts[0], parts[1])
			attrs[parts[0]] = parts[1]
		}
	}
	return attrs, nil
}

// WriteAttributes writes a map of attributes into the given writer using the
// git-credential "INPUT/OUTPUT" format.
//
// See: https://git-scm.com/docs/git-credential#IOFMT
func WriteAttributes(w io.Writer, attrs map[string]string, trace io.Writer) error {
	// Write the attributes in deterministic order for easier testing.
	keys := make([]string, 0, len(attrs))
	for k := range attrs {
		keys = append(keys, k)
	}
	sort.Strings(keys)
	for _, k := range keys {
		tracef(trace, "out: %s=%s", k, attrs[k])
		if _, err := fmt.Fprintf(w, "%s=%s\n", k, attrs[k]); err != nil {
			return err
		}
	}
	return nil
}

// tracef prints a debugging message that fits Git's existing conventions.
func tracef(w io.Writer, format string, a ...any) {
	fmt.Fprintf(w, name+": trace: "+format+"\n", a...)
}

// fatalf prints an error message that fits Git's existing conventions.
func fatalf(w io.Writer, format string, a ...any) {
	fmt.Fprintf(w, name+": fatal: "+format+"\n", a...)
}

// The name of the credential helper, shown in debugging output.
var name = path.Base(os.Args[0])
