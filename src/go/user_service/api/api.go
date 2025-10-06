/*
 * api.go
 *
 * Copyright (C) 2023 by Posit Software, PBC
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
	"bytes"
	"context"
	"database/sql"
	_ "embed"
	"encoding/json"
	"fmt"
	"io"
	"log/slog"
	"net/http"
	"strings"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/db"
	"github.com/imulab/go-scim/pkg/v2/handlerutil"
	scimjson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/service"
	"github.com/imulab/go-scim/pkg/v2/service/filter"
	"github.com/imulab/go-scim/pkg/v2/spec"
	"github.com/julienschmidt/httprouter"
	store "github.com/rstudio/rstudio-pro/src/go/user_service/store"
)

type AuthScheme int

const (
	OAuthBearerAuthScheme AuthScheme = iota
	HTTPBasicAuthScheme
	BaseUri          = "/scim/v2"
	MaxCreateRetries = 10
)

// CreateUserRetryResult represents the outcome of a user creation retry operation
type CreateUserRetryResult struct {
	Success  bool
	Response *service.CreateResponse
	Error    error
	Attempts int
}

type TokenScope struct {
	IsReadOnly    bool
	HasRootAccess bool
}

type Config struct {
	spec           *spec.ServiceProviderConfig
	tokens         map[string]TokenScope
	rootAttributes map[string]bool
}

func NewConfig() *Config {
	providerConfig := defaultServiceProviderConfig
	return &Config{&providerConfig, make(map[string]TokenScope), make(map[string]bool)}
}

func (config *Config) WithAuthSchemes(schemes ...AuthScheme) {
	for _, s := range schemes {
		config.spec.AuthSchemes = append(config.spec.AuthSchemes, authSchemes[s])
	}
}

func (config *Config) WithToken(token string, scope TokenScope) {
	config.tokens[token] = scope
}

// Attributes passed in here should be ones that are only accessible by
// request. e.g. "returned": "request" in the schema json.
func (config *Config) WithRootAttributes(attributes ...string) {
	for _, attr := range attributes {
		config.rootAttributes[attr] = true
	}
}

// NewRouter creates a new HTTP router using the default configuration.
func NewRouter(storeManager *store.StoreManager) (*httprouter.Router, error) {
	return NewRouterWithConfig(storeManager, NewConfig())
}

// NewRouterWithConfig creates a new HTTP router using the provided configuration.
func NewRouterWithConfig(storeManager *store.StoreManager, cfg *Config) (*httprouter.Router, error) {
	router := httprouter.New()
	router.SaveMatchedRoutePath = true

	// Service provider endpoints
	router.GET(BaseUri+"/ServiceProviderConfig", spConfigHandler(cfg))
	router.GET(BaseUri+"/Schemas", schemasHandler(cfg))
	router.GET(BaseUri+"/Schemas/:id", schemaByIdHandler(cfg))
	router.GET(BaseUri+"/ResourceTypes", resourceTypesHandler(cfg))
	router.GET(BaseUri+"/ResourceTypes/:id", resourceTypeByIdHandler(cfg))

	// User endpoints
	router.GET(BaseUri+"/Users/:id", getHandler(cfg, storeManager.UserStore))
	router.GET(BaseUri+"/Users", queryHandler(cfg, storeManager.UserStore))
	router.DELETE(BaseUri+"/Users/:id", deleteHandler(cfg, storeManager.UserStore))
	// TODO: These filters seem to be what go-scim uses in its reference
	// implementation, but I'm not sure they express what is required or
	// possible in SCIM. Note also that the filters are order-dependent.
	router.POST(BaseUri+"/Users", createHandler(cfg, store.UserResourceType(), storeManager.UserStore,
		UserFilter(storeManager), filter.ReadOnlyFilter(), filter.UUIDFilter()))
	router.PUT(BaseUri+"/Users/:id", replaceHandler(cfg, store.UserResourceType(),
		storeManager.UserStore, UserFilter(storeManager), filter.ReadOnlyFilter()))
	router.PATCH(BaseUri+"/Users/:id", patchHandler(cfg, storeManager.UserStore,
		UserFilter(storeManager), filter.ReadOnlyFilter()))

	// Group endpoints
	router.GET(BaseUri+"/Groups/:id", getHandler(cfg, storeManager.GroupStore))
	router.GET(BaseUri+"/Groups", queryHandler(cfg, storeManager.GroupStore))
	router.DELETE(BaseUri+"/Groups/:id", deleteHandler(cfg, storeManager.GroupStore))
	router.POST(BaseUri+"/Groups", createHandler(cfg, store.GroupResourceType(), storeManager.GroupStore,
		GroupFilter(storeManager), filter.ReadOnlyFilter(), filter.UUIDFilter()))
	router.PUT(BaseUri+"/Groups/:id", replaceHandler(cfg, store.GroupResourceType(),
		storeManager.GroupStore, GroupFilter(storeManager), filter.ReadOnlyFilter()))
	router.PATCH(BaseUri+"/Groups/:id", patchHandler(cfg, storeManager.GroupStore,
		GroupFilter(storeManager), filter.ReadOnlyFilter()))

	return router, nil
}

func spConfigHandler(config *Config) httprouter.Handle {
	// spec.ServiceProviderConfig cannot contain invalid JSON values and
	// does not contain an invalid JSON type, so we can ignore the error
	// here.
	bytes, _ := json.Marshal(config.spec)
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		// TODO: Set cache headers?
		res.Header().Set("Content-Type", spec.ApplicationScimJson)
		if _, err := res.Write(bytes); err != nil {
			slog.Error("Error writing response", "method", req.Method,
				"path", params.MatchedRoutePath(), "error", err)
			return
		}
	}, config))
}

func schemasHandler(config *Config) httprouter.Handle {
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		path := params.MatchedRoutePath()
		result := &service.QueryResponse{
			StartIndex: 1, Resources: []scimjson.Serializable{},
		}
		err := spec.Schemas().ForEachSchema(func(schema *spec.Schema) error {
			// TODO: Are we supposed to list the core schemas?
			if schema.ID() == spec.CoreSchemaId {
				return nil
			}
			result.Resources = append(result.Resources,
				scimjson.SchemaToSerializable(schema))
			return nil
		})
		if err != nil {
			slog.Error("Error serving schemas", "method", "GET",
				"path", path, "error", err)
			_ = handlerutil.WriteError(res, spec.ErrInternal)
			return
		}
		result.TotalResults = len(result.Resources)
		result.ItemsPerPage = len(result.Resources)
		// TODO: Set cache headers?
		err = handlerutil.WriteSearchResultToResponse(res, result)
		if err != nil {
			slog.Error("Error writing response", "method", "GET",
				"path", path, "error", err)
			_ = handlerutil.WriteError(res, spec.ErrInternal)
			return
		}
	}, config))
}

func schemaByIdHandler(config *Config) httprouter.Handle {
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		id := params.ByName("id")
		path := params.MatchedRoutePath()
		schema, ok := spec.Schemas().Get(id)
		if !ok {
			detail := fmt.Errorf("%w: schema not found", spec.ErrNotFound)
			_ = handlerutil.WriteError(res, detail)
			return
		}
		raw, err := scimjson.Serialize(scimjson.SchemaToSerializable(schema))
		if err != nil {
			slog.Error("Error serializing schema", "method", "GET",
				"path", path, "id", id, "error", err)
			_ = handlerutil.WriteError(res, spec.ErrInternal)
			return
		}
		// TODO: Set cache headers?
		res.Header().Set("Content-Type", spec.ApplicationScimJson)
		if _, err = res.Write(raw); err != nil {
			slog.Error("Error writing response", "method", "GET",
				"path", path, "id", id, "error", err)
			return
		}
	}, config))
}

func resourceTypesHandler(config *Config) httprouter.Handle {
	result := &service.QueryResponse{
		TotalResults: 2,
		StartIndex:   1,
		ItemsPerPage: 2,
		Resources: []scimjson.Serializable{
			scimjson.ResourceTypeToSerializable(store.UserResourceType()),
			scimjson.ResourceTypeToSerializable(store.GroupResourceType()),
		},
	}
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		path := params.MatchedRoutePath()
		// TODO: Set cache headers?
		err := handlerutil.WriteSearchResultToResponse(res, result)
		if err != nil {
			slog.Error("Error serving request", "method", "GET",
				"path", path, "error", err)
			_ = handlerutil.WriteError(res, spec.ErrInternal)
			return
		}
	}, config))
}

func resourceTypeByIdHandler(config *Config) httprouter.Handle {
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		id := params.ByName("id")
		path := params.MatchedRoutePath()

		var raw []byte
		var err error

		if id == store.UserResourceType().ID() {
			raw, err = scimjson.Serialize(scimjson.ResourceTypeToSerializable(store.UserResourceType()))
		} else if id == store.GroupResourceType().ID() {
			raw, err = scimjson.Serialize(scimjson.ResourceTypeToSerializable(store.GroupResourceType()))
		} else {
			detail := fmt.Errorf("%w: resource type not found", spec.ErrNotFound)
			_ = handlerutil.WriteError(res, detail)
			return
		}

		if err != nil {
			slog.Error("Error serializing resource type", "method", "GET",
				"path", path, "id", id, "error", err)
			_ = handlerutil.WriteError(res, spec.ErrInternal)
			return
		}

		// TODO: Set cache headers?
		res.Header().Set("Content-Type", spec.ApplicationScimJson)
		if _, err := res.Write(raw); err != nil {
			slog.Error("Error writing response", "method", "GET",
				"path", path, "id", id, "error", err)
			return
		}
	}, config))
}

func getHandler(config *Config, database db.DB) httprouter.Handle {
	scim := service.GetService(database)
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		id := params.ByName("id")
		proj, err := handlerutil.GetRequestProjection(req)
		if err != nil {
			// TODO: Can this generate non-user errors?
			_ = handlerutil.WriteError(res, err)
			return
		}
		scimReq := &service.GetRequest{ResourceID: id, Projection: proj}
		scimRes, err := scim.Do(req.Context(), scimReq)
		if err != nil {
			// TODO: Can this generate non-user errors?
			_ = handlerutil.WriteError(res, err)
			return
		}
		opt := optsFromProjection(proj)
		err = handlerutil.WriteResourceToResponse(res, scimRes.Resource, opt...)
		if err != nil {
			slog.Error("Error writing response", "method",
				req.Method, "path", params.MatchedRoutePath(),
				"id", id, "error", err)
			return
		}
	}, config))
}

func queryHandler(config *Config, database db.DB) httprouter.Handle {
	scim := service.QueryService(config.spec, database)
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		scimReq, err := handlerutil.QueryRequestFromGet(req)
		if err != nil {
			// These errors will always be ErrInvalidSyntax.
			_ = handlerutil.WriteError(res, err)
			return
		}
		resp, err := scim.Do(req.Context(), scimReq)
		if err != nil {
			// TODO: Can this generate non-user errors?
			_ = handlerutil.WriteError(res, err)
			return
		}
		opt := optsFromProjection(resp.Projection)
		err = handlerutil.WriteSearchResultToResponse(res, resp, opt...)
		if err != nil {
			slog.Error("Error writing response", "method",
				req.Method, "path", params.MatchedRoutePath(),
				"error", err)
			return
		}
	}, config))
}

func deleteHandler(config *Config, database db.DB) httprouter.Handle {
	svc := service.DeleteService(config.spec, database)
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		id := params.ByName("id")
		scimReq := &service.DeleteRequest{
			ResourceID:    id,
			MatchCriteria: handlerutil.MatchCriteria(req),
		}
		_, err := svc.Do(req.Context(), scimReq)
		if err != nil {
			// TODO: Can this generate non-user errors?
			_ = handlerutil.WriteError(res, err)
			return
		}
		res.WriteHeader(204)
	}, config))
}

func getRawDb(database db.DB) *sql.DB {

	//type assert database to store.UserStore
	rawDb := (*sql.DB)(nil)
	userStore, ok := database.(*store.UserStore)
	if ok {
		rawDb = userStore.Raw()
	}
	return rawDb
}

// readAndLogBody reads the request body, logs it for debugging, and restores it for further use
func readAndLogBody(req *http.Request, method, path, id string) ([]byte, error) {
	bodyBytes, err := io.ReadAll(req.Body)
	if err != nil {
		return nil, fmt.Errorf("%w: failed to read request body", spec.ErrInternal)
	}

	if len(bodyBytes) > 0 {
		if id != "" {
			slog.Debug("Request body", "method", method, "path", path, "id", id, "body", string(bodyBytes))
		} else {
			slog.Debug("Request body", "method", method, "path", path, "body", string(bodyBytes))
		}
	}

	// Restore the body for further use
	req.Body = io.NopCloser(bytes.NewReader(bodyBytes))
	return bodyBytes, nil
}

// executeCreateUserWithRetry performs user creation with retry logic for database conflicts
func executeCreateUserWithRetry(ctx context.Context, svc service.Create, req *service.CreateRequest, method, path string) *CreateUserRetryResult {
	var lastErr error

	for i := 0; i < MaxCreateRetries; i++ {
		res, err := svc.Do(ctx, req)
		if err != nil {
			lastErr = err
			if retryErr, ok := err.(*store.RetryError); ok {
				slog.Info("Retrying user creation", "attempt", i+1, "error", retryErr.Err)
				continue
			}
			slog.Error("Error creating user", "method", method, "path", path, "error", err)
			return &CreateUserRetryResult{
				Success:  false,
				Error:    err,
				Attempts: i + 1,
			}
		}
		return &CreateUserRetryResult{
			Success:  true,
			Response: res,
			Attempts: i + 1,
		}
	}

	slog.Error("Failed to create user after exhausting all retries", "method", method,
		"path", path, "maxRetries", MaxCreateRetries, "lastError", lastErr)

	return &CreateUserRetryResult{
		Success:  false,
		Error:    fmt.Errorf("%w: failed to create user after %d retries", spec.ErrInternal, MaxCreateRetries),
		Attempts: MaxCreateRetries,
	}
}

// createHandler creates a POST handler for any resource type with the provided resource filter.
// This handler can be reused for different resource types by passing the appropriate filter.
// Example usage:
//
//	createHandler(config, store.UserResourceType(), database, UserFilter(database), filter.ReadOnlyFilter())
//	createHandler(config, store.GroupResourceType(), database, GroupFilter(database), filter.ReadOnlyFilter())
func createHandler(config *Config, rt *spec.ResourceType, database db.DB, resourceFilter filter.ByResource, propFilters ...filter.ByProperty) httprouter.Handle {
	filters := []filter.ByResource{
		filter.ByPropertyToByResource(propFilters...),
		filter.MetaFilter(),
		filter.ByPropertyToByResource(filter.ValidationFilter(database)),
		resourceFilter,
	}
	svc := service.CreateService(rt, database, filters)
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		path := params.MatchedRoutePath()

		handleCreateSuccess := func(scimRes *service.CreateResponse) {
			// Note: handlerutil.WriteResourceToResponse(w, resp.Resource)
			// does not work correctly because it sets both headers and
			// calls w.Write(), which sets the status. This is ye old "can't
			// write headers after status, can't write status after body"
			// problem of net/http. So this is basically copy & paste from
			// that helper.
			raw, err := scimjson.Serialize(scimRes.Resource)
			if err != nil {
				// TODO: Log internal errors.
				_ = handlerutil.WriteError(res, err)
				return
			}
			res.Header().Set("Content-Type", spec.ApplicationScimJson)
			if location := scimRes.Resource.MetaLocationOrEmpty(); len(location) > 0 {
				res.Header().Set("Location", BaseUri+location)
			}
			if version := scimRes.Resource.MetaVersionOrEmpty(); len(version) > 0 {
				res.Header().Set("ETag", version)
			}
			res.WriteHeader(201)
			if _, err := res.Write(raw); err != nil {
				slog.Error("Error writing response", "method",
					req.Method, "path", path, "error", err)
			}
		}

		// Read and log the request body for debugging
		bodyBytes, err := readAndLogBody(req, req.Method, path, "")
		if err != nil {
			_ = handlerutil.WriteError(res, err)
			return
		}

		// retry up to 10 times if the err returned is a RetryError
		req.Body = io.NopCloser(bytes.NewBuffer(bodyBytes))
		scimReq := &service.CreateRequest{PayloadSource: req.Body}

		result := executeCreateUserWithRetry(req.Context(), svc, scimReq, req.Method, path)
		if result.Success {
			handleCreateSuccess(result.Response)
		} else {
			_ = handlerutil.WriteError(res, result.Error)
		}
	}, config))
}

// replaceHandler creates a PUT handler for any resource type with the provided resource filter.
// This handler can be reused for different resource types by passing the appropriate filter.
func replaceHandler(config *Config, rt *spec.ResourceType, database db.DB, resourceFilter filter.ByResource, propFilters ...filter.ByProperty) httprouter.Handle {
	filters := []filter.ByResource{
		filter.ByPropertyToByResource(propFilters...),
		filter.MetaFilter(),
		filter.ByPropertyToByResource(filter.ValidationFilter(database)),
		resourceFilter,
	}
	svc := service.ReplaceService(config.spec, rt, database, filters)
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		id := params.ByName("id")
		path := params.MatchedRoutePath()

		// Read and log the request body for debugging
		_, err := readAndLogBody(req, req.Method, path, id)
		if err != nil {
			_ = handlerutil.WriteError(res, err)
			return
		}

		scimReq := &service.ReplaceRequest{
			ResourceID:    id,
			PayloadSource: req.Body,
			MatchCriteria: handlerutil.MatchCriteria(req),
		}
		scimRes, err := svc.Do(req.Context(), scimReq)
		if err != nil {
			// TODO: Can this generate non-user errors?
			_ = handlerutil.WriteError(res, err)
			return
		}
		// FIXME: I think this is actually incorrect under the RFC, but
		// it is what go-scim does.
		if !scimRes.Replaced {
			res.WriteHeader(204)
			return
		}
		err = handlerutil.WriteResourceToResponse(res, scimRes.Resource)
		if err != nil {
			slog.Error("Error writing response", "method",
				req.Method, "path", path, "id", id, "error", err)
		}
	}, config))
}

// patchHandler creates a PATCH handler for any resource type with the provided resource filter.
// This handler can be reused for different resource types by passing the appropriate filter.
func patchHandler(config *Config, database db.DB, resourceFilter filter.ByResource, propFilters ...filter.ByProperty) httprouter.Handle {
	filters := []filter.ByResource{
		filter.ByPropertyToByResource(propFilters...),
		filter.MetaFilter(),
		filter.ByPropertyToByResource(filter.ValidationFilter(database)),
		resourceFilter,
	}
	svc := service.PatchService(config.spec, database, nil, filters)
	return logMiddleware(authMiddleware(func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		id := params.ByName("id")
		path := params.MatchedRoutePath()

		// Read and log the request body for debugging
		_, err := readAndLogBody(req, req.Method, path, id)
		if err != nil {
			_ = handlerutil.WriteError(res, err)
			return
		}

		scimReq := &service.PatchRequest{
			ResourceID:    id,
			PayloadSource: req.Body,
			MatchCriteria: handlerutil.MatchCriteria(req),
		}
		scimRes, err := svc.Do(req.Context(), scimReq)
		if err != nil {
			// TODO: Can this generate non-user errors?
			_ = handlerutil.WriteError(res, err)
			return
		}
		if !scimRes.Patched {
			res.WriteHeader(204)
			return
		}
		err = handlerutil.WriteResourceToResponse(res, scimRes.Resource)
		if err != nil {
			slog.Error("Error writing response", "method",
				req.Method, "path", path, "id", id, "error", err)
		}
	}, config))
}

func optsFromProjection(proj *crud.Projection) []scimjson.Options {
	var options []scimjson.Options
	if proj == nil {
		return options
	}
	if len(proj.Attributes) > 0 {
		options = append(options, scimjson.Include(proj.Attributes...))
	}
	if len(proj.ExcludedAttributes) > 0 {
		options = append(options, scimjson.Exclude(proj.ExcludedAttributes...))
	}
	return options
}

// Copy of the internal handlerutils.errMsg struct.
type scimError struct {
	Schemas  []string `json:"schemas"`
	Status   int      `json:"status"`
	ScimType string   `json:"scimType"`
	Detail   string   `json:"detail"`
}

var (
	defaultServiceProviderConfig spec.ServiceProviderConfig
	//go:embed assets/service_provider_config.json
	defaultConfigBytes []byte
	// Note: this is awful but necessary due to the use of embedded structs
	// in go-scim and the total lack of built-in authentication support.
	authSchemes = []struct {
		Type        string "json:\"type\""
		Name        string "json:\"name\""
		Description string "json:\"description\""
		SpecURI     string "json:\"specUri\""
		DocURI      string "json:\"documentationUri\""
	}{
		{
			Type:        "oauthbearertoken",
			Name:        "OAuth Bearer Token",
			Description: "Authentication scheme using the OAuth Bearer Token Standard",
			SpecURI:     "https://www.rfc-editor.org/info/rfc6750",
		},
		{
			Type:        "httpbasic",
			Name:        "HTTP Basic",
			Description: "Authentication scheme using the HTTP Basic Standard",
			SpecURI:     "http://www.rfc-editor.org/info/rfc2617",
		},
	}
)

type writerWrapper struct {
	res    http.ResponseWriter
	status int
}

func (wrapper *writerWrapper) Header() http.Header {
	return wrapper.res.Header()
}

func (wrapper *writerWrapper) Write(b []byte) (int, error) {
	return wrapper.res.Write(b)
}

func (wrapper *writerWrapper) WriteHeader(statusCode int) {
	wrapper.status = statusCode
	wrapper.res.WriteHeader(statusCode)
}

func logMiddleware(handle httprouter.Handle) httprouter.Handle {
	return func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		id := params.ByName("id")
		wrapper := &writerWrapper{res, http.StatusOK}
		handle(wrapper, req, params)
		if id != "" {
			slog.Debug("Serving request", "method", req.Method,
				"path", params.MatchedRoutePath(), "id", id,
				"status", wrapper.status)
		} else {
			slog.Debug("Serving request", "method", req.Method,
				"path", params.MatchedRoutePath(), "status",
				wrapper.status)
		}
	}
}

func authMiddleware(handle httprouter.Handle, cfg *Config) httprouter.Handle {
	return func(res http.ResponseWriter, req *http.Request, params httprouter.Params) {
		auth := req.Header.Get("Authorization")
		if auth == "" {
			slog.Error("Unauthorized request. No Authorization header")
			res.WriteHeader(http.StatusUnauthorized)
			return
		}
		token := auth[7:]
		if _, ok := cfg.tokens[token]; !ok {
			slog.Error("Unauthorized request. Invalid token")
			res.WriteHeader(http.StatusUnauthorized)
			return
		}
		scope := cfg.tokens[token]
		if !scope.HasRootAccess {
			attributes := req.URL.Query().Get("attributes")
			attrList := strings.Split(attributes, ",")
			for _, attr := range attrList {
				if cfg.rootAttributes[attr] {
					slog.Error("Unauthorized request. No root access")
					res.WriteHeader(http.StatusForbidden)
					return
				}
			}
		}
		if req.Method != http.MethodGet && scope.IsReadOnly {
			slog.Error("Unauthorized request. Read-only token")
			res.WriteHeader(http.StatusForbidden)
			return
		}
		handle(res, req, params)
	}
}

func init() {
	// Ensure that the embedded service provider configuration is OK.
	err := json.Unmarshal(defaultConfigBytes, &defaultServiceProviderConfig)
	if err != nil {
		panic(fmt.Sprintf("decoding service_provider_config.json: %v", err))
	}
}
