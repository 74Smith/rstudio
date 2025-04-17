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
	"errors"
	"fmt"
	"io"
	"log/slog"
	"net/http"
	"strings"

	"github.com/julienschmidt/httprouter"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/launcherclient"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/messages"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values"
	ve "github.com/rstudio/rstudio-pro/src/go/admin_ui/values/validation_errors"
)

type ConfigApiHandler func(*schema.SectionSchema, *values.Config) error

func logErrorMessage(msg string, err error, req *http.Request, params httprouter.Params) {
	slog.Error(msg, "error", err, "method", req.Method, "path", params.MatchedRoutePath())
}

func writeResponse(data []byte, res http.ResponseWriter, statusCode int) {
	res.WriteHeader(statusCode)
	if _, err := res.Write(data); err != nil {
		res.WriteHeader(http.StatusInternalServerError)
		slog.Error("Error writing response", "error", err)
		return
	}
	res.Header().Set("Content-Type", "application/json")
}

func writeErrorResponse(err error, req *http.Request, res http.ResponseWriter, params httprouter.Params, statusCode int) {
	logErrorMessage("Error processing request", err, req, params)
	respError := messages.NewValidationErrorFromError(err)
	data, err := json.Marshal(respError)
	if err != nil {
		res.WriteHeader(http.StatusInternalServerError)
		logErrorMessage("Error marshalling response", err, req, params)
		return
	}
	writeResponse(data, res, statusCode)
}

func validateMiddleware(next ConfigApiHandler) httprouter.Handle {
	return func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		schema := schema.GetConfigSchema()
		storeFactory := &values.DefaultStoreFactory{}

		currConfig, err := values.NewConfig(&schema, storeFactory)
		if err != nil {
			err = errors.New(fmt.Sprintf("Error loading config: %v", err))
			writeErrorResponse(err, req, res, params, http.StatusInternalServerError)
			return
		}

		var config *values.Section
		if req.Method == http.MethodPost {
			var data []byte
			if req.Body != nil {
				data, err = io.ReadAll(req.Body)
				if err != nil {
					err = errors.New(fmt.Sprintf("Error reading request body: %v", err))
					writeErrorResponse(err, req, res, params, http.StatusBadRequest)
					return
				}
			}
			config, err = values.ValidateUpdate(data, currConfig.RootSection, &schema)
			if config != nil {
				currConfig.RootSection = config
			}
		} else {
			config, err = values.ValidateConfig(currConfig.RootSection, &schema)
			currConfig.RootSection = config
		}

		if err != nil {
			if config == nil {
				writeErrorResponse(err, req, res, params, http.StatusBadRequest)
				return
			}
		}

		if next != nil && err == nil {
			err = next(&schema, currConfig)
			if err != nil {
				writeErrorResponse(err, req, res, params, http.StatusBadRequest)
				return
			}
		}
		status := http.StatusOK
		if err != nil && req.Method == http.MethodPost {
			status = http.StatusBadRequest
		}

		// write the config in the response
		data, err := json.Marshal(currConfig.RootSection)
		if err != nil {
			err = errors.New(fmt.Sprintf("Error marshalling response: %v", err))
			writeErrorResponse(err, req, res, params, http.StatusInternalServerError)
			return
		}

		writeResponse(data, res, status)
	}
}

func GetSchema() httprouter.Handle {
	return func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		writeResponse(schema.RawSchema, res, http.StatusOK)
	}
}

func GetValues() httprouter.Handle {
	return validateMiddleware(nil)
}

func SetValues() httprouter.Handle {
	return validateMiddleware(func(schema *schema.SectionSchema, config *values.Config) error {
		return config.SaveSections(schema)
	})
}

func ValidateValues() httprouter.Handle {
	return validateMiddleware(nil)
}

func translateReloadErrors(errs []launcherclient.ReloadError) ve.ValidationError {
	lines := []string{}
	errType := ve.LauncherGeneric
	genericError := false
	for _, e := range errs {
		line := fmt.Sprintf("When reloading cluster '%v': %v", e.Cluster, e.ErrorMessage)
		lines = append(lines, line)
		thisErrType := ve.LauncherGeneric
		if e.ErrorType == launcherclient.ErrLoad {
			thisErrType = ve.LauncherLoad
		} else if e.ErrorType == launcherclient.ErrValidate {
			thisErrType = ve.LauncherValidate
		} else if e.ErrorType == launcherclient.ErrSave {
			thisErrType = ve.LauncherSave
		}

		if errType == ve.LauncherGeneric && !genericError {
			errType = thisErrType
			genericError = errType == ve.LauncherGeneric
		} else if errType != thisErrType {
			errType = ve.LauncherGeneric
			genericError = true
		}
	}
	level := ve.ErrorLevel(ve.Error)
	if errType == ve.LauncherSave {
		level = ve.ErrorLevel(ve.Warning)
	}
	return ve.ValidationError{
		Level: level,
		Type: ve.ErrorType(errType),
		Message: strings.Join(lines, "\n"),
	}
}

func ReloadConfig() httprouter.Handle {
	return func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		lc, err := launcherclient.NewLauncherClient()
		if err != nil {
			writeErrorResponse(err, req, res, params, http.StatusInternalServerError)
			return
		}

		reloadErrs, err := lc.ReloadConfig()
		if err != nil {
			writeErrorResponse(err, req, res, params, http.StatusInternalServerError)
			return
		}

		body := []byte("{\"success\":true}")
		if len(reloadErrs) > 0 {
			translated := translateReloadErrors(reloadErrs)
			body, err = json.Marshal(translated)
			if err != nil {
				res.WriteHeader(http.StatusInternalServerError)
				logErrorMessage("Error marshalling response", err, req, params)
				return
			}
			writeResponse(body, res, http.StatusUnprocessableEntity)
			return
		}
		writeResponse(body, res, http.StatusOK)
	}
}
