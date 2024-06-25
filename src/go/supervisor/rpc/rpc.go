// Package rpc provides a client for Workbench's JSON RPC protocol.
package rpc

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net"
	"net/http"
	"os"
	"strings"
)

var (
	// There are no ambient credentials for a session to contact the
	// Workbench server.
	ErrNoSessionCredentials = fmt.Errorf("no Workbench session credentials found")

	// The RPC socket cannot be found.
	ErrNoRPCSocket = fmt.Errorf("no Workbench RPC socket")

	// An malformed RPC method was support.
	ErrMalformedMethod = fmt.Errorf("non-OK status code")

	// The RPC response did not have the expected status code.
	ErrResponseNotOK = fmt.Errorf("non-OK status code")

	// The RPC response did not have an application/json content-type.
	ErrNonJSONResponse = fmt.Errorf("non-JSON response")
)

// A JSON RPC client for the Workbench server.
type Client struct {
	hc      *http.Client
	baseURL string
	cookie  string
}

// DefaultClient returns a JSON RPC client for the Workbench server backing the
// current session, if possible, or an error.
func DefaultClient() (*Client, error) {
	// Check if we're inside a session with a valid auth cookie, and
	// otherwise require root to read the RPC secret key file.
	authCookie := os.Getenv("RS_SESSION_RPC_COOKIE")
	if authCookie == "" {
		return nil, ErrNoSessionCredentials
	}
	// If the remote server address is known, use that; otherwise try the
	// local RPC socket.
	baseURL := os.Getenv("RS_SERVER_ADDRESS")
	if baseURL != "" {
		return NewClient(baseURL, authCookie)
	}
	socketPath := os.Getenv("RS_SERVER_RPC_SOCKET_PATH")
	if socketPath == "" {
		socketPath = "/run/rstudio-server/rstudio-rserver/session-server-rpc.socket"
	}
	if _, err := os.Stat(socketPath); err != nil {
		return nil, ErrNoRPCSocket
	}
	dialFn := func(ctx context.Context, _, _ string) (net.Conn, error) {
		return (&net.Dialer{}).DialContext(ctx, "unix", socketPath)
	}
	return &Client{
		hc: &http.Client{
			Transport: &http.Transport{
				DialContext: dialFn,
			},
		},
		baseURL: "http://unix",
		cookie:  authCookie,
	}, nil
}

// NewClient returns a JSON RPC client for the Workbench server with a given
// base URL and using the given auth cookie for authentication.
func NewClient(baseURL, authCookie string) (*Client, error) {
	return &Client{
		hc:      &http.Client{},
		baseURL: baseURL,
		cookie:  authCookie,
	}, nil
}

// Call invokes the JSON RPC method with the given parameters using this client
// and returns the response or an error.
func (c *Client) Call(ctx context.Context, method string, params []any) (*json.RawMessage, error) {
	if !strings.HasPrefix(method, "/") {
		return nil, ErrMalformedMethod
	}
	body := Request{Method: method, Params: params}
	buf := &bytes.Buffer{}
	if err := json.NewEncoder(buf).Encode(&body); err != nil {
		return nil, newRPCError(method, err)
	}
	req, err := http.NewRequestWithContext(ctx, "POST", c.baseURL+method,
		buf)
	if err != nil {
		return nil, newRPCError(method, err)
	}
	if c.cookie != "" {
		req.Header.Set("X-RS-Session-Server-RPC-Cookie", c.cookie)
	}
	resp, err := c.hc.Do(req)
	if err != nil {
		return nil, newRPCError(method, err)
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		return nil, newRPCStatusCodeError(method, resp.StatusCode)
	}
	if resp.Header.Get("content-type") != "application/json" {
		return nil, newRPCError(method, ErrNonJSONResponse)
	}
	data, err := io.ReadAll(resp.Body)
	if err != nil {
		return nil, newRPCError(method, err)
	}
	msg := json.RawMessage(data)
	return &msg, nil
}

// IDToken invokes the RPC method to retrieve a user's OIDC ID token.
func (c *Client) IDToken(ctx context.Context) (string, error) {
	const method = "/id_token"
	raw, err := c.Call(ctx, method, nil)
	if err != nil {
		return "", err
	}
	type idTokenResponse struct {
		Error  *errorResponse `json:"error"`
		Result bool           `json:"result"`
		Token  string         `json:"token"`
	}
	resp := &idTokenResponse{}
	if err := json.Unmarshal(*raw, resp); err != nil {
		return "", newRPCError(method, err)
	}
	if resp.Error != nil {
		return "", newRPCRespnseError(method, resp.Error)
	}
	return resp.Token, nil
}

// OAuthToken invokes the RPC method to retrieve a user's OAuth access token for
// a given issuer and scope.
func (c *Client) OAuthToken(ctx context.Context, issuer, scope string) (string, error) {
	const method = "/oauth_token"
	raw, err := c.Call(ctx, method, []any{issuer, scope})
	if err != nil {
		return "", err
	}
	type oauthTokenResponse struct {
		Error  *errorResponse `json:"error"`
		Result bool           `json:"result"`
		Token  string         `json:"access_token"`
	}
	resp := &oauthTokenResponse{}
	if err := json.Unmarshal(*raw, resp); err != nil {
		return "", newRPCError(method, err)
	}
	if resp.Error != nil {
		return "", newRPCRespnseError(method, resp.Error)
	}
	return resp.Token, nil
}

// The body of a Workbench RPC request.
type Request struct {
	Method   string         `json:"method"`
	Params   []any          `json:"params,omitempty"`
	KwParams map[string]any `json:"kwparams,omitempty"`
}

type errorResponse struct {
	Code    int    `json:"code"`
	Message string `json:"message"`
}

type rpcError struct {
	method string
	code   int
	err    error
	resp   *errorResponse
}

func newRPCError(method string, err error) *rpcError {
	return &rpcError{method, 0, err, nil}
}

func newRPCStatusCodeError(method string, code int) *rpcError {
	return &rpcError{method, code, ErrResponseNotOK, nil}
}

func newRPCRespnseError(method string, resp *errorResponse) *rpcError {
	return &rpcError{method, 0, nil, resp}
}

func (e *rpcError) Error() string {
	if e.code != 0 {
		return fmt.Sprintf("RPC request %s failed with status code %d",
			e.method, e.code)
	}
	if e.err != nil {
		return fmt.Sprintf("RPC request %s failed: %v", e.method, e.err)
	}
	if e.resp != nil {
		return fmt.Sprintf("RPC request %s failed: %s", e.method,
			e.resp.Message)
	}
	return fmt.Sprintf("RPC request %s failed", e.method)
}

func (e *rpcError) Is(err error) bool {
	return errors.Is(err, e.err)
}
