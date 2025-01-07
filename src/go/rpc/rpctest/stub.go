// Package rpctest provides test helpers for JSON RPC clients.
package rpctest

import (
	"encoding/json"
	"net/http"
	"net/http/httptest"

	"github.com/rstudio/rstudio-pro/src/go/rpc"
)

// NewStub returns an RPC client and close function for an httptest server with
// the given handler function.
func NewStub(handler func(w http.ResponseWriter, r *rpc.Request)) (*rpc.Client, func()) {
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		req := rpc.Request{}
		json.NewDecoder(r.Body).Decode(&req)
		handler(w, &req)
	}))
	client, _ := rpc.NewClient(srv.URL, "")
	return client, func() { srv.Close() }
}
