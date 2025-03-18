/*
 * api.go
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
package api

import (
	"encoding/json"
	"log/slog"
	"net/http"

	"github.com/julienschmidt/httprouter"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values"
)

func validate() error {
	return nil
}

func GetSchema(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
	res.Header().Set("Content-Type", "application/json")

	if _, err := res.Write(schema.RawSchema); err != nil {
		slog.Error("Error writing response", "method", req.Method,
			"path", params.MatchedRoutePath(), "error", err)
		return
	}
}

func GetValues(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
	res.Header().Set("Content-Type", "application/json")

	schema, err := schema.NewConfigSchema()
	if err != nil {
		slog.Error("Error loading schema", "error", err)
		res.WriteHeader(http.StatusInternalServerError)
		return
	}

	storeFactory := &values.DefaultStoreFactory{}
	configValues, err := values.NewConfig(schema, storeFactory)
	if err != nil {
		slog.Error("Error loading config values", "error", err)
		res.WriteHeader(http.StatusInternalServerError)
		return
	}

	data, err := json.Marshal(configValues)
	if err != nil {
		slog.Error("Error marshalling config values", "error", err)
		res.WriteHeader(http.StatusInternalServerError)
		return
	}

	if _, err := res.Write(data); err != nil {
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
