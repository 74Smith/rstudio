package main

import (
	_ "embed"
	"log/slog"
	"net/http"
	"github.com/julienschmidt/httprouter"
)

//go:embed schema.json
var schemaJson []byte

//go:embed values-sample.json
var sampleValues []byte

func validate() error {
	return nil
}

func GetSchema(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
	res.Header().Set("Content-Type", "application/json")

	if _, err := res.Write(schemaJson); err != nil {
		slog.Error("Error writing response", "method", req.Method,
			"path", params.MatchedRoutePath(), "error", err)
		return
	}
}

func GetValues(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
	res.Header().Set("Content-Type", "application/json")

	if _, err := res.Write(sampleValues); err != nil {
		slog.Error("Error writing response", "method", req.Method,
			"path", params.MatchedRoutePath(), "error", err)
		return
	}
}

func SetValues(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
	if validate() != nil {
		// TODO: return error
		return
	}
	// TODO: write config
	GetValues(res, req, params)
}

func ValidateValues(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
	if validate() != nil {
		// TODO: return error
		return
	}
	GetValues(res, req, params)
}

func ReloadConfig(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
	body := []byte("{\"success\":true}")
	res.Header().Set("Content-Type", "application/json")
	if _, err := res.Write(body); err != nil {
		slog.Error("Error writing response", "method", req.Method,
			"path", params.MatchedRoutePath(), "error", err)
		return
	}
}
