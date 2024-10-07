package rpc

import (
	"context"
	"encoding/json"
	"errors"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
)

func TestNoCredentials(t *testing.T) {
	_, err := DefaultClient()
	if !errors.Is(err, ErrNoSessionCredentials) {
		t.Fatalf("got: %v, want: %v", err, ErrNoSessionCredentials)
	}
}

func TestDefaultCredentials(t *testing.T) {
	addr := "http://localhost:8787"
	t.Setenv("RS_SESSION_RPC_COOKIE", "authCookie")
	t.Setenv("RS_SERVER_ADDRESS", addr)
	client, err := DefaultClient()
	if err != nil {
		t.Fatalf("expected no error, got: %v", err)
	}
	if client.baseURL != addr {
		t.Errorf("want: %v, got: %v", addr, client.baseURL)
	}
}

func TestDefaultCredentialsWithSocket(t *testing.T) {
	t.Setenv("RS_SESSION_RPC_COOKIE", "authCookie")
	_, err := DefaultClient()
	if err != nil && err != ErrNoRPCSocket {
		t.Fatalf("expected no error, got: %v", err)
	}
}

func TestMalformedMethod(t *testing.T) {
	client, _ := NewClient("", "authCookie")
	_, err := client.Call(context.TODO(), "bad", []any{})
	if !errors.Is(err, ErrMalformedMethod) {
		t.Fatalf("got: %v, want: %v", err, ErrMalformedMethod)
	}
}

func TestInvalidParams(t *testing.T) {
	client, _ := NewClient("", "authCookie")
	// Channels can't be marshalled to JSON.
	ch := make(chan int, 1)
	_, err := client.Call(context.TODO(), "/method", []any{ch})
	if err == nil {
		t.Fatal("expected an error, got none")
	}
	if !strings.Contains(err.Error(), "json: unsupported type") {
		t.Fatalf("unexpected error: %v", err)
	}
}

func TestNonURL(t *testing.T) {
	client, _ := NewClient("bad", "authCookie")
	_, err := client.Call(context.TODO(), "/method", []any{})
	if !strings.Contains(err.Error(), "unsupported protocol scheme") {
		t.Fatalf("unexpected error: %v", err)
	}
}

func TestBadURL(t *testing.T) {
	client, _ := NewClient("http://localhost:57865", "authCookie")
	_, err := client.Call(context.TODO(), "/method", []any{})
	if !strings.Contains(err.Error(), "connection refused") {
		t.Fatalf("unexpected error: %v", err)
	}
}

func TestNotOK(t *testing.T) {
	client, close := newRPCStub(func(w http.ResponseWriter, r *Request) {
		w.WriteHeader(500)
	})
	defer close()
	_, err := client.Call(context.TODO(), "/method", []any{})
	if !errors.Is(err, ErrResponseNotOK) {
		t.Fatalf("got: %v, want: %v", err, ErrResponseNotOK)
	}
}

func TestNotJSON(t *testing.T) {
	client, close := newRPCStub(func(w http.ResponseWriter, r *Request) {
		w.WriteHeader(200)
	})
	defer close()
	_, err := client.Call(context.TODO(), "/method", []any{})
	if !errors.Is(err, ErrNonJSONResponse) {
		t.Fatalf("got: %v, want: %v", err, ErrNonJSONResponse)
	}
}

func TestCall(t *testing.T) {
	client, close := newRPCStub(func(w http.ResponseWriter, r *Request) {
		w.Header().Add("content-type", "application/json")
		w.Write([]byte(`{"result":true}`))
	})
	defer close()
	_, err := client.Call(context.TODO(), "/method", []any{})
	if err != nil {
		t.Fatalf("unexpected error: %v", err)
	}
}

func TestMethodsNoErrors(t *testing.T) {
	client, close := newRPCStub(func(w http.ResponseWriter, r *Request) {
		w.Header().Add("content-type", "application/json")
		switch r.Method {
		case "/id_token":
			w.Write([]byte(`{"token":"f9fa52357ef3a854"}`))
		case "/oauth_token":
			w.Write([]byte(`{"access_token":"03087bbad7666738"}`))
		case "/delegated_azure_token":
			w.Write([]byte(`{"result":false}`))
		default:
			w.WriteHeader(400)
		}
	})
	defer close()
	tests := []struct {
		Name string
		Fn   func(*Client) error
	}{
		{
			Name: "IDToken",
			Fn: func(c *Client) error {
				_, err := c.IDToken(context.TODO())
				return err
			},
		},
		{
			Name: "OAuthToken",
			Fn: func(c *Client) error {
				_, err := c.OAuthToken(context.TODO(), "", "")
				return err
			},
		},
		{
			Name: "DelegatedAzureToken",
			Fn: func(c *Client) error {
				_, err := c.DelegatedAzureToken(context.TODO(), "")
				return err
			},
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			if err := tc.Fn(client); err != nil {
				t.Errorf("test %d: unexpected error: %v", i, err)
			}
		})
	}
}

func TestMethodsMalformedResponse(t *testing.T) {
	client, close := newRPCStub(func(w http.ResponseWriter, r *Request) {
		w.Header().Add("content-type", "application/json")
		switch r.Method {
		case "/id_token", "/oauth_token", "/delegated_azure_token":
			w.Write([]byte(`{"result":"bad"}`))
		default:
			w.WriteHeader(400)
		}
	})
	defer close()
	tests := []struct {
		Name string
		Fn   func(*Client) error
	}{
		{
			Name: "IDToken",
			Fn: func(c *Client) error {
				_, err := c.IDToken(context.TODO())
				return err
			},
		},
		{
			Name: "OAuthToken",
			Fn: func(c *Client) error {
				_, err := c.OAuthToken(context.TODO(), "", "")
				return err
			},
		},
		{
			Name: "DelegatedAzureToken",
			Fn: func(c *Client) error {
				_, err := c.DelegatedAzureToken(context.TODO(), "")
				return err
			},
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			err := tc.Fn(client)
			if !strings.Contains(err.Error(), "cannot unmarshal") {
				t.Errorf("test %d: unexpected error: %v", i, err)
			}
		})
	}
}

func TestMethodsErrorResponse(t *testing.T) {
	client, close := newRPCStub(func(w http.ResponseWriter, r *Request) {
		w.Header().Add("content-type", "application/json")
		switch r.Method {
		case "/id_token", "/oauth_token", "/delegated_azure_token":
			w.Write([]byte(`{"error":{"code":100,"message":"an error occurred"}}`))
		default:
			w.WriteHeader(400)
		}
	})
	defer close()
	tests := []struct {
		Name string
		Fn   func(*Client) error
	}{
		{
			Name: "IDToken",
			Fn: func(c *Client) error {
				_, err := c.IDToken(context.TODO())
				return err
			},
		},
		{
			Name: "OAuthToken",
			Fn: func(c *Client) error {
				_, err := c.OAuthToken(context.TODO(), "", "")
				return err
			},
		},
		{
			Name: "DelegatedAzureToken",
			Fn: func(c *Client) error {
				_, err := c.DelegatedAzureToken(context.TODO(), "")
				return err
			},
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			err := tc.Fn(client)
			if !strings.Contains(err.Error(), "an error occurred") {
				t.Errorf("test %d: unexpected error: %v", i, err)
			}
		})
	}
}

func TestMethodsCallError(t *testing.T) {
	client, close := newRPCStub(func(w http.ResponseWriter, r *Request) {
		w.WriteHeader(500)
	})
	defer close()
	tests := []struct {
		Name string
		Fn   func(*Client) error
	}{
		{
			Name: "IDToken",
			Fn: func(c *Client) error {
				_, err := c.IDToken(context.TODO())
				return err
			},
		},
		{
			Name: "OAuthToken",
			Fn: func(c *Client) error {
				_, err := c.OAuthToken(context.TODO(), "", "")
				return err
			},
		},
		{
			Name: "DelegatedAzureToken",
			Fn: func(c *Client) error {
				_, err := c.DelegatedAzureToken(context.TODO(), "")
				return err
			},
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			err := tc.Fn(client)
			if !errors.Is(err, ErrResponseNotOK) {
				t.Errorf("test %d: unexpected error: %v", i, err)
			}
		})
	}
}

func TestErrorMsg(t *testing.T) {
	tests := []struct {
		Name     string
		Err      error
		Expected string
	}{
		{
			Name:     "Generic",
			Err:      newRPCError("/method", nil),
			Expected: "RPC request /method failed",
		},
		{
			Name:     "NotOK",
			Err:      newRPCStatusCodeError("/method", 500),
			Expected: "RPC request /method failed with status code 500",
		},
		{
			Name: "ErrResponse",
			Err: newRPCRespnseError("/method", &errorResponse{
				Code:    100,
				Message: "Error executing method",
			}),
			Expected: "RPC request /method failed: Error executing method",
		},
	}
	for i, tc := range tests {
		t.Run(tc.Name, func(t *testing.T) {
			msg := tc.Err.Error()
			if msg != tc.Expected {
				t.Errorf("test %d: want: %q, got: %q", i,
					tc.Expected, msg)
			}
		})
	}
}

func newRPCStub(handler func(w http.ResponseWriter, r *Request)) (*Client, func()) {
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		req := Request{}
		json.NewDecoder(r.Body).Decode(&req)
		handler(w, &req)
	}))
	client, _ := NewClient(srv.URL, "")
	return client, func() { srv.Close() }
}
