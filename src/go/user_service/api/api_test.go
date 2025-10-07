/*
 * api_test.go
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
	"encoding/json"
	"fmt"
	"io"
	"log/slog"
	"net/http"
	"net/http/httptest"
	"os"
	"strings"
	"testing"

	scimjson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/service"
	"github.com/imulab/go-scim/pkg/v2/spec"
	"github.com/julienschmidt/httprouter"
	"gopkg.in/check.v1"

	"github.com/rstudio/rstudio-pro/src/go/user_service/store"
)

const (
	userReadToken = "read-token"
	rootReadToken = "root-read-token"
	writeToken    = "write-token"
)

// An io.Reader that always returns an error.
type errReader struct{}

// Read implements io.Reader.
func (e errReader) Read([]byte) (int, error) {
	return 0, fmt.Errorf("cannot read")
}

// Wraps an existing httptest.ResponseRecorder but always returns an error on
// Write().
type errRecorder struct {
	internal *httptest.ResponseRecorder
}

func (e *errRecorder) Result() *http.Response {
	return e.internal.Result()
}

// Header implements http.ResponseWriter.
func (e *errRecorder) Header() http.Header {
	return e.internal.Header()
}

// Write implements http.ResponseWriter.
func (e *errRecorder) Write([]byte) (int, error) {
	return 0, fmt.Errorf("cannot write")
}

// WriteHeader implements http.ResponseWriter.
func (e *errRecorder) WriteHeader(statusCode int) {
	e.internal.WriteHeader(statusCode)
}

type ApiSuite struct {
	Router   *httprouter.Router
	SampleId string
	Resource *prop.Resource
	DB       *store.StoreManager
}

func NewApiSuite(storeManager *store.StoreManager) (*ApiSuite, error) {
	// Initialize the database schema
	if err := storeManager.InitializeSchema(); err != nil {
		return nil, fmt.Errorf("failed to initialize schema: %w", err)
	}

	cfg := NewConfig()
	cfg.WithToken(userReadToken, TokenScope{IsReadOnly: true, HasRootAccess: false})
	cfg.WithToken(rootReadToken, TokenScope{IsReadOnly: true, HasRootAccess: true})
	cfg.WithToken(writeToken, TokenScope{IsReadOnly: false, HasRootAccess: false})
	cfg.WithRootAttributes("userName")
	router, err := NewRouterWithConfig(storeManager, cfg)
	return &ApiSuite{router, "", nil, storeManager}, err
}

func (suite *ApiSuite) SetUpSuite(c *check.C) {
	// Environment setup for consistent test behavior
	os.Setenv("WORKBENCH_NAMED_USER_LIMIT", "999")
}

func (suite *ApiSuite) TearDownSuite(c *check.C) {
	// Clean up environment variables
	os.Unsetenv("WORKBENCH_NAMED_USER_LIMIT")
	os.Unsetenv("WORKBENCH_MIN_GROUP_ID")
}

func (suite *ApiSuite) SetUpTest(c *check.C) {
	// Clear all stores to ensure test isolation
	if userStore := suite.DB.UserStore; userStore != nil {
		err := userStore.Clear(context.TODO())
		if err != nil {
			c.Logf("Warning: Could not clear user store: %v", err)
		}
	}
	if groupStore := suite.DB.GroupStore; groupStore != nil {
		err := groupStore.Clear(context.TODO())
		if err != nil {
			c.Logf("Warning: Could not clear group store: %v", err)
		}
	}

	// Create a fresh sample user for each test
	suite.createSampleUser(c)
	c.Assert(suite.Resource, check.NotNil, check.Commentf("Failed to create sample user"))
	c.Assert(suite.SampleId, check.Not(check.Equals), "", check.Commentf("Sample user ID should not be empty"))
}

func (suite *ApiSuite) TearDownTest(c *check.C) {
	// Clean up is handled by SetUpTest clearing stores
	// Reset sample user state
	suite.Resource = nil
	suite.SampleId = ""
}

func (suite *ApiSuite) createSampleUser(c *check.C) {
	postBody := `{
  "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
  "userName": "user1@example.com",
  "emails": [{
      "primary": true,
      "value": "user1@example.com",
      "type": "work"
  }]
}`
	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(postBody), writeToken)
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	if res.Result().StatusCode == 201 {
		bytes, _ := io.ReadAll(res.Result().Body)
		suite.Resource = prop.NewResource(store.UserResourceType())
		err := scimjson.Deserialize(bytes, suite.Resource)
		if err == nil {
			suite.SampleId = resourceValueAt(suite.Resource, "id").(string)
		}
	}
}

func (suite *ApiSuite) TestConfiguration(c *check.C) {
	var out spec.ServiceProviderConfig
	cfg := NewConfig()
	cfg.WithAuthSchemes(OAuthBearerAuthScheme)
	cfg.WithToken(userReadToken, TokenScope{IsReadOnly: true, HasRootAccess: false})
	cfg.WithToken(writeToken, TokenScope{IsReadOnly: false, HasRootAccess: true})
	cfg.WithRootAttributes(store.UserExtURI + ":shadowPassword")
	storeManager, err := store.NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	router, err := NewRouterWithConfig(storeManager, cfg)
	c.Assert(err, check.IsNil)
	req := newRequestWithAuth("GET", "http://localhost"+BaseUri+"/ServiceProviderConfig", nil, userReadToken)
	res := httptest.NewRecorder()
	router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&out)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(&out, check.DeepEquals, cfg.spec)
}

func (suite *ApiSuite) TestResourceTypes(c *check.C) {
	var list service.QueryResponse
	var e scimError
	var rt spec.ResourceType
	req := newRequestWithAuth("GET", "http://localhost"+BaseUri+"/ResourceTypes", nil, userReadToken)
	res := httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	json.NewDecoder(res.Result().Body).Decode(&list)
	c.Check(list.TotalResults, check.Equals, 2)
	c.Check(list.Resources, check.HasLen, 2)
	// Check we fail on non-existent resource types.
	req.URL.Path = "" + BaseUri + "/ResourceTypes/1"
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 404)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	json.NewDecoder(res.Result().Body).Decode(&e)
	c.Check(e.ScimType, check.Equals, spec.ErrNotFound.Type)
	// Check we can retrieve the user resource type.
	req.URL.Path = fmt.Sprintf(""+BaseUri+"/ResourceTypes/%s",
		store.UserResourceType().ID())
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	json.NewDecoder(res.Result().Body).Decode(&rt)
	c.Check(&rt, check.DeepEquals, store.UserResourceType())
}

func (suite *ApiSuite) TestLookup(c *check.C) {
	var res *httptest.ResponseRecorder
	var req *http.Request
	var e scimError
	var list service.QueryResponse
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Users/1000", nil, userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&e)
	c.Check(res.Result().StatusCode, check.Equals, 404)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(e.ScimType, check.Equals, spec.ErrNotFound.Type)
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Users?startIndex=1&count=100", nil, userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&list)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	// We should have one user, the test fixture.
	c.Check(list.TotalResults, check.Equals, 1)
	c.Check(list.StartIndex, check.Equals, 1)
}

// TestUserFlow tests a user creation/update scenario derived from Okta's
// documentation: https://developer.okta.com/docs/reference/scim/scim-20/
func (suite *ApiSuite) TestUserFlow(c *check.C) {
	var err error
	var res *httptest.ResponseRecorder
	var req *http.Request
	var user *prop.Resource
	var body []byte
	var list service.QueryResponse

	// Okta will search for the user before creating it. Check that there is
	// no existing user with a given username.
	// https://developer.okta.com/docs/reference/scim/scim-20/#determine-if-the-user-already-exists
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Users", nil, userReadToken)
	req.URL.RawQuery = "filter=userName%20eq%20%22test.user%40okta.local%22&startIndex=1&count=100"
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&list)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(list.TotalResults, check.Equals, 0)
	c.Check(list.StartIndex, check.Equals, 1)

	// Check that the user can be created.
	// https://developer.okta.com/docs/reference/scim/scim-20/#create-the-user
	postBody := `{
    "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
    "userName": "test.user@okta.local",
    "name": {
        "givenName": "Test",
        "familyName": "User"
    },
    "emails": [{
        "primary": true,
        "value": "test.user@okta.local",
        "type": "work"
    }],
    "displayName": "Test User",
    "locale": "en-US",
    "externalId": "00ujl29u0le5T6Aj10h7",
    "groups": [],
    "password": "1mz050nq",
    "active": true
}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(postBody), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 201)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	body, _ = io.ReadAll(res.Result().Body)
	user = prop.NewResource(store.UserResourceType())
	err = scimjson.Deserialize(body, user)
	c.Assert(err, check.IsNil)
	c.Assert(user.ResourceType(), check.DeepEquals, store.UserResourceType())
	c.Check(resourceValueAt(user, "username"), check.Equals,
		"test.user@okta.local")
	c.Check(resourceValueAt(user, "active"), check.Equals, true)
	// We should not get the password back.
	c.Check(resourceValueAt(user, "password"), check.Equals, nil)

	// Check that we can look the user up directly.
	// https://developer.okta.com/docs/reference/scim/scim-20/#retrieve-the-user
	id := resourceValueAt(user, "id")
	req.Method = "GET"
	req.URL.Path = res.Result().Header.Get("location")
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	body, _ = io.ReadAll(res.Result().Body)
	user = prop.NewResource(store.UserResourceType())
	err = scimjson.Deserialize(body, user)
	c.Assert(err, check.IsNil)
	c.Assert(user.ResourceType(), check.DeepEquals, store.UserResourceType())
	c.Check(resourceValueAt(user, "id"), check.Equals, id)

	// Check that we can search for the user now.
	req.URL.Path = "" + BaseUri + "/Users"
	req.URL.RawQuery = "filter=userName%20eq%20%22test.user%40okta.local%22&startIndex=1&count=100"
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&list)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(list.TotalResults, check.Equals, 1)
	c.Check(list.StartIndex, check.Equals, 1)

	// Check that we can replace the user entry. Okta apparently does this by
	// retrieving the user and then modifying its fields, so this should be a
	// reasonable emulation.
	// https://developer.okta.com/docs/reference/scim/scim-20/#update-the-user
	nav := user.Navigator()
	c.Assert(nav.HasError(), check.Equals, false)
	c.Assert(nav.Dot("displayName").HasError(), check.Equals, false)
	c.Assert(nav.Replace("Another Excited User").HasError(), check.Equals, false)
	nav.Retract()
	c.Assert(nav.Dot("locale").HasError(), check.Equals, false)
	c.Assert(nav.Delete().HasError(), check.Equals, false)
	nav.Retract()
	c.Assert(nav.Dot("externalId").HasError(), check.Equals, false)
	c.Assert(nav.Delete().HasError(), check.Equals, false)
	putBody, err := scimjson.Serialize(user)
	c.Assert(err, check.IsNil)

	req = newRequestWithAuth("PUT", fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", id), bytes.NewReader(putBody), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	body, _ = io.ReadAll(res.Result().Body)
	user = prop.NewResource(store.UserResourceType())
	err = scimjson.Deserialize(body, user)
	c.Assert(err, check.IsNil)
	c.Assert(user.ResourceType(), check.DeepEquals, store.UserResourceType())
	// Name should have been replaced.
	c.Check(resourceValueAt(user, "displayName"), check.Equals,
		"Another Excited User")
	// Some properties have been dropped as well.
	c.Check(resourceValueAt(user, "locale"), check.Equals, nil)
	c.Check(resourceValueAt(user, "externalId"), check.Equals, nil)

	// Check that we can patch the user entry.
	// https://developer.okta.com/docs/reference/scim/scim-20/#update-a-specific-user-patch
	patchBody := `{
    "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
    "Operations": [{
        "op": "replace",
        "value": {
            "active": false
        }
    }]
}`
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", id), strings.NewReader(patchBody), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	body, _ = io.ReadAll(res.Result().Body)
	user = prop.NewResource(store.UserResourceType())
	err = scimjson.Deserialize(body, user)
	c.Assert(err, check.IsNil)
	c.Assert(user.ResourceType(), check.DeepEquals, store.UserResourceType())
	c.Check(resourceValueAt(user, "active"), check.Equals, false)
}

// Test behaviour when search queries are invalid.
func (suite *ApiSuite) TestBadSearchQueries(c *check.C) {
	var e scimError
	req := newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Users?startIndex=a&count=100", nil, userReadToken)
	res := httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&e)
	c.Check(res.Result().StatusCode, check.Equals, 400)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(e.ScimType, check.Equals, spec.ErrInvalidSyntax.Type)
	c.Check(e.Detail, check.Matches, ".+startIndex.+")
}

// Test behaviour around failures to read the request body. Currently we return
// ErrInternal on read (connection) failures. It's possible that a better one
// would be ErrInvalidSyntax, but honestly these are very unlikely to reach the
// client anyway.
func (suite *ApiSuite) TestReadFailures(c *check.C) {
	var res *httptest.ResponseRecorder
	var req *http.Request
	var e scimError

	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", errReader{}, writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&e)
	c.Check(res.Result().StatusCode, check.Equals, 500)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(e.ScimType, check.Equals, spec.ErrInternal.Type)
	c.Check(e.Detail, check.Matches, ".+failed to read request body")

	req.Method = "PUT"
	req.URL.Path = fmt.Sprintf(""+BaseUri+"/Users/%s", suite.SampleId)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&e)
	c.Check(res.Result().StatusCode, check.Equals, 500)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(e.ScimType, check.Equals, spec.ErrInternal.Type)
	c.Check(e.Detail, check.Matches, ".+failed to read request body")

	req.Method = "PATCH"
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&e)
	c.Check(res.Result().StatusCode, check.Equals, 500)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(e.ScimType, check.Equals, spec.ErrInternal.Type)
	c.Check(e.Detail, check.Matches, ".+failed to read request body")
}

// Test behaviour around failures to write the response body.
func (suite *ApiSuite) TestWriteFailures(c *check.C) {
	var req *http.Request
	var body []byte
	res := &errRecorder{nil}

	postBody := `{
  "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
  "userName": "user2@example.com",
  "emails": [{
      "primary": true,
      "value": "user2@example.com",
      "type": "work"
  }]
}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(postBody), writeToken)
	res.internal = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 201)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	body, _ = io.ReadAll(res.Result().Body)
	c.Check(body, check.HasLen, 0)

	user := suite.Resource.Clone()
	nav := user.Navigator()
	c.Assert(nav.HasError(), check.Equals, false)
	c.Assert(nav.Dot("emails").HasError(), check.Equals, false)
	c.Assert(nav.At(0).HasError(), check.Equals, false)
	c.Assert(nav.Dot("value").HasError(), check.Equals, false)
	c.Assert(nav.Replace("user1rocks@example.com").HasError(), check.Equals, false)
	putBody, err := scimjson.Serialize(user)
	c.Assert(err, check.IsNil)

	req = newRequestWithAuth("PUT", fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", suite.SampleId), bytes.NewReader(putBody), writeToken)
	res.internal = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	body, _ = io.ReadAll(res.Result().Body)
	c.Check(body, check.HasLen, 0)

	patchBody := `{
    "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
    "Operations": [{
        "op": "add",
        "value": {
            "active": true
        }
    }]
}`
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", suite.SampleId), strings.NewReader(patchBody), writeToken)
	res.internal = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	body, _ = io.ReadAll(res.Result().Body)
	c.Check(body, check.HasLen, 0)
}

func (suite *ApiSuite) TestAuth(c *check.C) {
	var res *httptest.ResponseRecorder
	var req *http.Request

	// Test that we can't access the API without a token.
	req = httptest.NewRequest("GET", "http://localhost"+BaseUri+"/Users", nil)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 401)

	// Test that we can't access the API with an invalid token.
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Users", nil, "invalid-token")
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 401)

	// Test that we can't POST with a read-only token.
	postBody := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user1@example.com",
		"emails": [{
				"primary": true,
				"value": "user1@example.com",
				"type": "work"
		}]
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(postBody), userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

	// Test that we can't PUT with a read-only token.
	req = newRequestWithAuth("PUT", fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", suite.SampleId), strings.NewReader(postBody), userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

	// Test that we can't DELETE with a read-only token.
	req = newRequestWithAuth("DELETE", fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", suite.SampleId), nil, userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

	// Test that we can't PATCH with a read-only token.
	patchBody := `{
    "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
    "Operations": [{
        "op": "replace",
        "value": {
            "active": false
        }
    }]
}`
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", suite.SampleId), strings.NewReader(patchBody), userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

	// Test that we can't access root attributes with a read-only user token.
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Users", nil, userReadToken)
	req.URL.RawQuery = "attributes=userName"
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

	// Test that we can access root attributes with a read-only root token.
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Users", nil, rootReadToken)
	req.URL.RawQuery = "attributes=userName"
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
}

// TestGroupFlow tests a complete group creation/update/delete scenario
func (suite *ApiSuite) TestGroupFlow(c *check.C) {
	var err error
	var res *httptest.ResponseRecorder
	var req *http.Request
	var group *prop.Resource
	var body []byte
	var list service.QueryResponse

	// First, check that there are no existing groups with our test name
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Groups", nil, userReadToken)
	req.URL.RawQuery = "filter=displayName%20eq%20%22Test%20Group%22&startIndex=1&count=100"
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&list)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals, spec.ApplicationScimJson)
	c.Check(list.TotalResults, check.Equals, 0)
	c.Check(list.StartIndex, check.Equals, 1)

	// Create a new group with just displayName
	postBody := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Test Group"
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(postBody), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 201)
	c.Check(res.Result().Header.Get("content-type"), check.Equals, spec.ApplicationScimJson)
	c.Check(res.Result().Header.Get("Location"), check.Matches, ".*/Groups/.*")

	body, _ = io.ReadAll(res.Result().Body)
	group = prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(body, group)
	c.Assert(err, check.IsNil)
	c.Assert(group.ResourceType(), check.DeepEquals, store.GroupResourceType())
	c.Check(resourceValueAt(group, "displayName"), check.Equals, "Test Group")

	// Check that posixGroupName was auto-generated
	posixName := resourceValueAt(group, store.GroupExtURI, "posixGroupName")
	c.Check(posixName, check.Equals, "test_group")

	// Check that posixGroupId was auto-assigned
	groupId := resourceValueAt(group, store.GroupExtURI, "posixGroupId")
	c.Check(groupId, check.Not(check.Equals), 0)

	// Test group retrieval by ID
	id := resourceValueAt(group, "id").(string)
	req = newRequestWithAuth("GET", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", id), nil, userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals, spec.ApplicationScimJson)

	body, _ = io.ReadAll(res.Result().Body)
	retrievedGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(body, retrievedGroup)
	c.Assert(err, check.IsNil)
	c.Check(resourceValueAt(retrievedGroup, "id"), check.Equals, id)
	c.Check(resourceValueAt(retrievedGroup, "displayName"), check.Equals, "Test Group")

	// Test group search/query
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Groups", nil, userReadToken)
	req.URL.RawQuery = "filter=displayName%20eq%20%22Test%20Group%22&startIndex=1&count=100"
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&list)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(list.TotalResults, check.Equals, 1)
	c.Check(list.StartIndex, check.Equals, 1)

	// Test group replacement (PUT)
	nav := group.Navigator()
	c.Assert(nav.Dot("displayName").HasError(), check.Equals, false)
	c.Assert(nav.Replace("Updated Test Group").HasError(), check.Equals, false)
	nav.Retract()

	// Update posix group name too
	c.Assert(nav.Dot(store.GroupExtURI).HasError(), check.Equals, false)
	c.Assert(nav.Dot("posixGroupName").HasError(), check.Equals, false)
	c.Assert(nav.Replace("updated_test_group").HasError(), check.Equals, false)

	putBody, err := scimjson.Serialize(group)
	c.Assert(err, check.IsNil)

	req = newRequestWithAuth("PUT", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", id), bytes.NewReader(putBody), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals, spec.ApplicationScimJson)

	body, _ = io.ReadAll(res.Result().Body)
	updatedGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(body, updatedGroup)
	c.Assert(err, check.IsNil)
	c.Check(resourceValueAt(updatedGroup, "displayName"), check.Equals, "Updated Test Group")
	c.Check(resourceValueAt(updatedGroup, store.GroupExtURI, "posixGroupName"), check.Equals, "updated_test_group")

	// Test group patch (PATCH)
	patchBody := `{
		"schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
		"Operations": [{
			"op": "replace",
			"path": "displayName",
			"value": "Patched Test Group"
		}]
	}`
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", id), strings.NewReader(patchBody), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals, spec.ApplicationScimJson)

	body, _ = io.ReadAll(res.Result().Body)
	patchedGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(body, patchedGroup)
	c.Assert(err, check.IsNil)
	c.Check(resourceValueAt(patchedGroup, "displayName"), check.Equals, "Patched Test Group")

	// Test group deletion
	req = newRequestWithAuth("DELETE", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", id), nil, writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 204)

	// Verify group is deleted
	req = newRequestWithAuth("GET", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", id), nil, userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 404)
}

// TestGroupWithCustomAttributes tests creating a group with custom posix attributes
func (suite *ApiSuite) TestGroupWithCustomAttributes(c *check.C) {
	postBody := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Custom Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupId": 5000,
			"posixGroupName": "custom_group"
		}
	}`

	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(postBody), writeToken)
	res := httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 201)

	body, _ := io.ReadAll(res.Result().Body)
	group := prop.NewResource(store.GroupResourceType())
	err := scimjson.Deserialize(body, group)
	c.Assert(err, check.IsNil)

	c.Check(resourceValueAt(group, "displayName"), check.Equals, "Custom Group")
	c.Check(resourceValueAt(group, store.GroupExtURI, "posixGroupName"), check.Equals, "custom_group")
	c.Check(resourceValueAt(group, store.GroupExtURI, "posixGroupId"), check.Equals, int64(5000))

}

// TestGroupNameCollisions tests various collision scenarios
func (suite *ApiSuite) TestGroupNameCollisions(c *check.C) {
	// Create a user first to test user/group name collision
	userBody := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:User",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
		],
		"userName": "collision@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "collision_name"
		}
	}`
	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(userBody), writeToken)
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	userResponseBody, _ := io.ReadAll(res.Result().Body)
	user := prop.NewResource(store.UserResourceType())
	err := scimjson.Deserialize(userResponseBody, user)
	c.Assert(err, check.IsNil)

	// Try to create a group with the same posix name - should fail
	groupBody := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Collision Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "collision_name"
		}
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(groupBody), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 409) // Conflict due to uniqueness constraint

	var scimErr scimError
	json.NewDecoder(res.Result().Body).Decode(&scimErr)
	c.Check(scimErr.ScimType, check.Equals, "uniqueness")
	c.Check(scimErr.Detail, check.Matches, ".*conflicts with existing user.*")

	// Create a group successfully with different name
	groupBody = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "First Group"
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(groupBody), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	groupResponseBody, _ := io.ReadAll(res.Result().Body)
	group1 := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(groupResponseBody, group1)
	c.Assert(err, check.IsNil)
	group1PosixName := resourceValueAt(group1, store.GroupExtURI, "posixGroupName").(string)

	// Try to create another group with the same posix name - should fail
	groupBody = fmt.Sprintf(`{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Second Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "%s"
		}
	}`, group1PosixName)
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(groupBody), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 409) // Conflict due to uniqueness constraint

	json.NewDecoder(res.Result().Body).Decode(&scimErr)
	c.Check(scimErr.ScimType, check.Equals, "uniqueness")
	c.Check(scimErr.Detail, check.Matches, ".*already taken.*")

	// Test for Issue #8740: Creating groups with duplicate displayName
	// Create a group with a specific displayName
	duplicateDisplayNameGroup := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "group_ZVNFshLIJZ"
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(duplicateDisplayNameGroup), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	duplicateGroupResponseBody, _ := io.ReadAll(res.Result().Body)
	duplicateGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(duplicateGroupResponseBody, duplicateGroup)
	c.Assert(err, check.IsNil)

	// Try to create another group with the exact same displayName - should return 409 Conflict, not 500
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(duplicateDisplayNameGroup), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 409) // Should be Conflict (409), not Internal Server Error (500)

	var duplicateDisplayNameErr scimError
	json.NewDecoder(res.Result().Body).Decode(&duplicateDisplayNameErr)
	c.Check(duplicateDisplayNameErr.Status, check.Equals, 409)
	c.Check(duplicateDisplayNameErr.ScimType, check.Equals, "uniqueness")
	c.Check(duplicateDisplayNameErr.Detail, check.Matches, ".*already exists.*")
}

// TestGroupErrors tests various error scenarios
func (suite *ApiSuite) TestGroupErrors(c *check.C) {
	var res *httptest.ResponseRecorder
	var req *http.Request
	var e scimError

	// Test 404 for non-existent group
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Groups/999999", nil, userReadToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&e)
	c.Check(res.Result().StatusCode, check.Equals, 404)
	c.Check(e.ScimType, check.Equals, spec.ErrNotFound.Type)

	// Test invalid JSON
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader("{invalid json"), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 400) // Bad Request

	// Test missing required schema
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(`{"displayName": "Test"}`), writeToken)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 400) // Bad Request
}

// TestGroupResourceTypeEndpoint tests the ResourceType endpoint specifically for groups
func (suite *ApiSuite) TestGroupResourceTypeEndpoint(c *check.C) {
	var rt spec.ResourceType

	// Test retrieving the group resource type
	req := newRequestWithAuth("GET", fmt.Sprintf("http://localhost"+BaseUri+"/ResourceTypes/%s", store.GroupResourceType().ID()), nil, userReadToken)
	res := httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals, spec.ApplicationScimJson)

	json.NewDecoder(res.Result().Body).Decode(&rt)
	c.Check(&rt, check.DeepEquals, store.GroupResourceType())
	c.Check(rt.ID(), check.Equals, "Group")
	c.Check(rt.Name(), check.Equals, "Group")
}

// TestGroupAuthAndPermissions tests authentication and permission scenarios for groups
func (suite *ApiSuite) TestGroupAuthAndPermissions(c *check.C) {
	// Create a test group first
	postBody := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Auth Test Group"
	}`
	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(postBody), writeToken)
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	body, _ := io.ReadAll(res.Result().Body)
	group := prop.NewResource(store.GroupResourceType())
	err := scimjson.Deserialize(body, group)
	c.Assert(err, check.IsNil)
	groupId := resourceValueAt(group, "id").(string)

	// Test that we can read groups with read-only token
	req = newRequestWithAuth("GET", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), nil, userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)

	// Test that we can't POST with a read-only token
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(postBody), userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

	// Test that we can't PUT with a read-only token
	req = newRequestWithAuth("PUT", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), strings.NewReader(postBody), userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

	// Test that we can't DELETE with a read-only token
	req = newRequestWithAuth("DELETE", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), nil, userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

	// Test that we can't PATCH with a read-only token
	patchBody := `{
		"schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
		"Operations": [{
			"op": "replace",
			"path": "displayName",
			"value": "Modified Name"
		}]
	}`
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), strings.NewReader(patchBody), userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 403)

}

// TestGroupMembershipFlow tests complete group membership operations
func (suite *ApiSuite) TestGroupMembershipFlow(c *check.C) {
	// First create some users to add as group members
	user1Body := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "member1@example.com",
		"active": true
	}`
	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(user1Body), writeToken)
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	user1ResponseBody, _ := io.ReadAll(res.Result().Body)
	user1 := prop.NewResource(store.UserResourceType())
	err := scimjson.Deserialize(user1ResponseBody, user1)
	c.Assert(err, check.IsNil)
	user1Id := resourceValueAt(user1, "id").(string)
	user1Name := resourceValueAt(user1, "userName").(string)

	// Create second user
	user2Body := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "member2@example.com",
		"active": true
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(user2Body), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	user2ResponseBody, _ := io.ReadAll(res.Result().Body)
	user2 := prop.NewResource(store.UserResourceType())
	err = scimjson.Deserialize(user2ResponseBody, user2)
	c.Assert(err, check.IsNil)
	user2Id := resourceValueAt(user2, "id").(string)
	user2Name := resourceValueAt(user2, "userName").(string)

	// Create a group with initial members
	groupWithMembersBody := fmt.Sprintf(`{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Team Group",
		"members": [
			{
				"value": "%s",
				"display": "%s"
			}
		]
	}`, user1Id, user1Name)
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(groupWithMembersBody), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	groupResponseBody, _ := io.ReadAll(res.Result().Body)
	group := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(groupResponseBody, group)
	c.Assert(err, check.IsNil)
	groupId := resourceValueAt(group, "id").(string)

	// Verify the group was created with the member
	c.Check(resourceValueAt(group, "displayName"), check.Equals, "Team Group")
	members := resourceValueAt(group, "members")
	c.Assert(members, check.NotNil)
	membersSlice, ok := members.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(membersSlice), check.Equals, 1)

	// Verify member details
	member1, ok := membersSlice[0].(map[string]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(member1["value"], check.Equals, user1Id)
	c.Check(member1["display"], check.Equals, user1Name)

	// Test retrieving the group to verify members are persisted
	req = newRequestWithAuth("GET", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), nil, userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)

	retrievedGroupBody, _ := io.ReadAll(res.Result().Body)
	retrievedGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(retrievedGroupBody, retrievedGroup)
	c.Assert(err, check.IsNil)

	// Verify members are still there
	retrievedMembers := resourceValueAt(retrievedGroup, "members")
	c.Assert(retrievedMembers, check.NotNil)
	retrievedMembersSlice, ok := retrievedMembers.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(retrievedMembersSlice), check.Equals, 1)

	// Test adding a second member using PATCH
	addMemberPatch := fmt.Sprintf(`{
		"schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
		"Operations": [{
			"op": "add",
			"path": "members",
			"value": [{
				"value": "%s",
				"display": "%s"
			}]
		}]
	}`, user2Id, user2Name)
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), strings.NewReader(addMemberPatch), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)

	patchedGroupBody, _ := io.ReadAll(res.Result().Body)
	patchedGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(patchedGroupBody, patchedGroup)
	c.Assert(err, check.IsNil)

	// Verify both members are now present
	patchedMembers := resourceValueAt(patchedGroup, "members")
	c.Assert(patchedMembers, check.NotNil)
	patchedMembersSlice, ok := patchedMembers.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(patchedMembersSlice), check.Equals, 2)

	// Test replacing all members using PUT - use the same approach as the working user test
	// First GET the group, modify it, then PUT it back
	req = newRequestWithAuth("GET", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), nil, userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)

	getGroupBody, _ := io.ReadAll(res.Result().Body)
	existingGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(getGroupBody, existingGroup)
	c.Assert(err, check.IsNil)

	// Now modify the group using the navigator like the successful user test does
	nav := existingGroup.Navigator()
	c.Assert(nav.HasError(), check.Equals, false)

	// Replace members with only user2
	c.Assert(nav.Dot("members").HasError(), check.Equals, false)
	newMembers := []interface{}{
		map[string]interface{}{
			"value":   user2Id,
			"$ref":    "/Users/" + user2Id,
			"display": user2Name,
		},
	}
	c.Assert(nav.Replace(newMembers).HasError(), check.Equals, false)

	putBody, err := scimjson.Serialize(existingGroup)
	c.Assert(err, check.IsNil)

	req = newRequestWithAuth("PUT", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), bytes.NewReader(putBody), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)

	replacedGroupBody, _ := io.ReadAll(res.Result().Body)
	replacedGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(replacedGroupBody, replacedGroup)
	c.Assert(err, check.IsNil)

	// Verify only user2 is now a member (user1 should be removed)
	replacedMembers := resourceValueAt(replacedGroup, "members")
	c.Assert(replacedMembers, check.NotNil)
	replacedMembersSlice, ok := replacedMembers.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(replacedMembersSlice), check.Equals, 1)

	finalMember, ok := replacedMembersSlice[0].(map[string]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(finalMember["value"], check.Equals, user2Id)
	c.Check(finalMember["display"], check.Equals, user2Name)

	// Test removing all members using PATCH replace with empty array
	removeAllMembersPatch := `{
		"schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
		"Operations": [{
			"op": "replace",
			"path": "members",
			"value": []
		}]
	}`
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), strings.NewReader(removeAllMembersPatch), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)

	emptyGroupBody, _ := io.ReadAll(res.Result().Body)
	emptyGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(emptyGroupBody, emptyGroup)
	c.Assert(err, check.IsNil)

	// Verify no members remain
	emptyMembers := resourceValueAt(emptyGroup, "members")
	if emptyMembers != nil {
		emptyMembersSlice, ok := emptyMembers.([]interface{})
		if ok {
			c.Check(len(emptyMembersSlice), check.Equals, 0)
		}
	}

}

// TestGroupMembershipErrors tests error scenarios for group membership
func (suite *ApiSuite) TestGroupMembershipErrors(c *check.C) {

	// Test creating a group with invalid member (non-existent user)
	invalidMemberBody := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Invalid Group",
		"members": [
			{
				"value": "nonexistent-user-id",
				"display": "Non Existent User"
			}
		]
	}`
	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(invalidMemberBody), writeToken)
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	// This might succeed at creation but fail during member validation, depending on implementation
	// The exact behavior depends on whether the API validates member existence during creation

	// Test adding invalid member via PATCH
	// First create a valid group
	validGroupBody := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Valid Group"
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(validGroupBody), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	groupBody, _ := io.ReadAll(res.Result().Body)
	group := prop.NewResource(store.GroupResourceType())
	err := scimjson.Deserialize(groupBody, group)
	c.Assert(err, check.IsNil)
	groupId := resourceValueAt(group, "id").(string)

	// Try to add invalid member
	invalidPatch := `{
		"schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
		"Operations": [{
			"op": "add",
			"path": "members",
			"value": [{
				"value": "invalid-user-id",
				"display": "Invalid User"
			}]
		}]
	}`
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), strings.NewReader(invalidPatch), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	// The response might be 400 Bad Request or might succeed depending on validation strategy

	// Test malformed member structure
	malformedPatch := `{
		"schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
		"Operations": [{
			"op": "add",
			"path": "members",
			"value": [{
				"badfield": "invalid"
			}]
		}]
	}`
	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), strings.NewReader(malformedPatch), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	// Should return 400 Bad Request for malformed member structure

}

// TestGroupMemberRemoval tests the fix for the SCIM group member removal bug
// where removing a member using a PATCH operation with path filter expression
// like 'members[value eq "XX"]' would fail with "noTarget" error
// Related to: https://github.com/imulab/go-scim/issues/96
// Checks for: https://github.com/rstudio/rstudio-pro/issues/8805
func (suite *ApiSuite) TestGroupMemberRemoval(c *check.C) {
	// Create two test users
	user1Body := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "memberremoval1@example.com",
		"active": true
	}`
	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(user1Body), writeToken)
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	user1ResponseBody, _ := io.ReadAll(res.Result().Body)
	user1 := prop.NewResource(store.UserResourceType())
	err := scimjson.Deserialize(user1ResponseBody, user1)
	c.Assert(err, check.IsNil)
	user1Id := resourceValueAt(user1, "id").(string)

	user2Body := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "memberremoval2@example.com",
		"active": true
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(user2Body), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	user2ResponseBody, _ := io.ReadAll(res.Result().Body)
	user2 := prop.NewResource(store.UserResourceType())
	err = scimjson.Deserialize(user2ResponseBody, user2)
	c.Assert(err, check.IsNil)
	user2Id := resourceValueAt(user2, "id").(string)

	// Create a group with both users as members
	groupBody := fmt.Sprintf(`{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Member Removal Test Group",
		"members": [
			{
				"value": "%s",
				"display": "User One"
			},
			{
				"value": "%s",
				"display": "User Two"
			}
		]
	}`, user1Id, user2Id)

	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(groupBody), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	groupResponseBody, _ := io.ReadAll(res.Result().Body)
	group := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(groupResponseBody, group)
	c.Assert(err, check.IsNil)
	groupId := resourceValueAt(group, "id").(string)

	// Verify the group has both members initially
	req = newRequestWithAuth("GET", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), nil, userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)

	getGroupBody, _ := io.ReadAll(res.Result().Body)
	initialGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(getGroupBody, initialGroup)
	c.Assert(err, check.IsNil)

	// Check that we have 2 members initially
	initialMembers := resourceValueAt(initialGroup, "members")
	c.Assert(initialMembers, check.NotNil)
	initialMembersSlice, ok := initialMembers.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(initialMembersSlice), check.Equals, 2)

	// Now send a PATCH request to remove user1
	// This is the operation that was failing with "noTarget: no target at index '1' from 'members'"
	removeMemberPatch := fmt.Sprintf(`{
		"schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
		"Operations": [{
			"op": "remove",
			"path": "members[value eq \"%s\"]"
		}]
	}`, user1Id)

	req = newRequestWithAuth("PATCH", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), strings.NewReader(removeMemberPatch), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)

	// The key test - this should return 200 OK, not 400 Bad Request
	c.Check(res.Result().StatusCode, check.Equals, 200)

	// If we get 400, check for the specific error
	if res.Result().StatusCode == 400 {
		var scimErr scimError
		json.NewDecoder(res.Result().Body).Decode(&scimErr)
		c.Log("SCIM Error:", scimErr.Detail)
		c.Fail() // Fail the test if we got a 400 error
	}

	// Verify the group now only has user2 as a member
	req = newRequestWithAuth("GET", fmt.Sprintf("http://localhost"+BaseUri+"/Groups/%s", groupId), nil, userReadToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)

	finalGroupBody, _ := io.ReadAll(res.Result().Body)
	finalGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(finalGroupBody, finalGroup)
	c.Assert(err, check.IsNil)

	// Verify that only one member remains (user2)
	finalMembers := resourceValueAt(finalGroup, "members")
	c.Assert(finalMembers, check.NotNil)
	finalMembersSlice, ok := finalMembers.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(finalMembersSlice), check.Equals, 1)

	// Verify it's the correct member (user2, not user1)
	finalMember := finalMembersSlice[0].(map[string]interface{})
	c.Check(finalMember["value"], check.Equals, user2Id)
}

// TestGroupMembershipQueries tests querying groups by member
func (suite *ApiSuite) TestGroupMembershipQueries(c *check.C) {
	// Create a user first
	userBody := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "queryuser@example.com",
		"active": true
	}`
	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(userBody), writeToken)
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	userResponseBody, _ := io.ReadAll(res.Result().Body)
	user := prop.NewResource(store.UserResourceType())
	err := scimjson.Deserialize(userResponseBody, user)
	c.Assert(err, check.IsNil)
	userId := resourceValueAt(user, "id").(string)
	userName := resourceValueAt(user, "userName").(string)

	// Create a group with this user as member
	groupWithMemberBody := fmt.Sprintf(`{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Query Test Group",
		"members": [
			{
				"value": "%s",
				"display": "%s"
			}
		]
	}`, userId, userName)
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(groupWithMemberBody), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	groupResponseBody, _ := io.ReadAll(res.Result().Body)
	group := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(groupResponseBody, group)
	c.Assert(err, check.IsNil)
	groupId := resourceValueAt(group, "id").(string)

	// Create another group without this user as member
	emptyGroupBody := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Empty Test Group"
	}`
	req = newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Groups", strings.NewReader(emptyGroupBody), writeToken)
	res = httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)

	emptyGroupResponseBody, _ := io.ReadAll(res.Result().Body)
	emptyGroup := prop.NewResource(store.GroupResourceType())
	err = scimjson.Deserialize(emptyGroupResponseBody, emptyGroup)
	c.Assert(err, check.IsNil)

	// Query for groups that have this specific user as a member
	var list service.QueryResponse
	memberFilter := fmt.Sprintf("members.value eq \"%s\"", userId)
	req = newRequestWithAuth("GET", "http://localhost"+BaseUri+"/Groups", nil, userReadToken)
	req.URL.RawQuery = fmt.Sprintf("filter=%s&startIndex=1&count=100",
		strings.ReplaceAll(memberFilter, " ", "%20"))
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	json.NewDecoder(res.Result().Body).Decode(&list)

	// Should find exactly one group (the one with our user as member)
	c.Check(list.TotalResults, check.Equals, 1)
	if len(list.Resources) > 0 {
		foundGroup := list.Resources[0]
		foundGroupResource := prop.NewResource(store.GroupResourceType())
		foundGroupBytes, _ := json.Marshal(foundGroup)
		err = scimjson.Deserialize(foundGroupBytes, foundGroupResource)
		if err == nil {
			foundId := resourceValueAt(foundGroupResource, "id").(string)
			c.Check(foundId, check.Equals, groupId)
		}
	}

}

func (suite *ApiSuite) TestExecuteCreateUserWithRetry_Success(c *check.C) {
	logBuf := setupTestLogger()
	defer logBuf.Reset()

	mockSvc := &mockCreateService{
		responses: []mockResponse{
			{response: &service.CreateResponse{}, err: nil},
		},
	}

	result := executeCreateUserWithRetry(context.Background(), mockSvc, &service.CreateRequest{}, "POST", "/scim/v2/Users")

	c.Assert(result.Success, check.Equals, true)
	c.Assert(result.Attempts, check.Equals, 1)
	c.Assert(mockSvc.callCount, check.Equals, 1)

	// Check that no error or retry messages are logged for successful operations
	logOutput := logBuf.String()
	c.Check(strings.Contains(logOutput, "Error creating user"), check.Equals, false)
	c.Check(strings.Contains(logOutput, "Retrying user creation"), check.Equals, false)
	c.Check(strings.Contains(logOutput, "Failed to create user"), check.Equals, false)
}

func (suite *ApiSuite) TestExecuteCreateUserWithRetry_RetryOnRetryError(c *check.C) {
	logBuf := setupTestLogger()
	defer logBuf.Reset()

	retryErr := &store.RetryError{Err: fmt.Errorf("database conflict")}
	mockSvc := &mockCreateService{
		responses: []mockResponse{
			{response: nil, err: retryErr},
			{response: nil, err: retryErr},
			{response: &service.CreateResponse{}, err: nil},
		},
	}

	result := executeCreateUserWithRetry(context.Background(), mockSvc, &service.CreateRequest{}, "POST", "/scim/v2/Users")

	c.Assert(result.Success, check.Equals, true)
	c.Assert(result.Attempts, check.Equals, 3)
	c.Assert(mockSvc.callCount, check.Equals, 3)

	// Check that retry attempts were logged at INFO level with underlying error
	logOutput := logBuf.String()
	c.Check(strings.Contains(logOutput, "Retrying user creation"), check.Equals, true)
	c.Check(strings.Contains(logOutput, "database conflict"), check.Equals, true)
	// Should see two retry log entries (attempts 1 and 2)
	retryCount := strings.Count(logOutput, "Retrying user creation")
	c.Check(retryCount, check.Equals, 2)
}

func (suite *ApiSuite) TestExecuteCreateUserWithRetry_NonRetryError(c *check.C) {
	logBuf := setupTestLogger()
	defer logBuf.Reset()

	nonRetryErr := fmt.Errorf("validation error")
	mockSvc := &mockCreateService{
		responses: []mockResponse{
			{response: nil, err: nonRetryErr},
		},
	}

	result := executeCreateUserWithRetry(context.Background(), mockSvc, &service.CreateRequest{}, "POST", "/scim/v2/Users")

	c.Assert(result.Success, check.Equals, false)
	c.Assert(result.Error, check.Equals, nonRetryErr)
	c.Assert(result.Attempts, check.Equals, 1)
	c.Assert(mockSvc.callCount, check.Equals, 1)

	// Check that error was logged at ERROR level with specific error details
	logOutput := logBuf.String()
	c.Check(strings.Contains(logOutput, "Error creating user"), check.Equals, true)
	c.Check(strings.Contains(logOutput, "validation error"), check.Equals, true)
	c.Check(strings.Contains(logOutput, "POST"), check.Equals, true)
	c.Check(strings.Contains(logOutput, "/scim/v2/Users"), check.Equals, true)
}

func (suite *ApiSuite) TestExecuteCreateUserWithRetry_ExhaustedRetries(c *check.C) {
	logBuf := setupTestLogger()
	defer logBuf.Reset()

	retryErr := &store.RetryError{Err: fmt.Errorf("persistent conflict")}
	// Create enough retry errors to exhaust all attempts
	responses := make([]mockResponse, MaxCreateRetries)
	for i := 0; i < MaxCreateRetries; i++ {
		responses[i] = mockResponse{response: nil, err: retryErr}
	}

	mockSvc := &mockCreateService{responses: responses}

	result := executeCreateUserWithRetry(context.Background(), mockSvc, &service.CreateRequest{}, "POST", "/scim/v2/Users")

	c.Assert(result.Success, check.Equals, false)
	c.Assert(result.Attempts, check.Equals, MaxCreateRetries)
	c.Assert(mockSvc.callCount, check.Equals, MaxCreateRetries)

	// Check for retry exhaustion error message
	c.Check(strings.Contains(result.Error.Error(), "failed to create user after"), check.Equals, true)

	// Check that final failure was logged at ERROR level with all context
	logOutput := logBuf.String()
	c.Check(strings.Contains(logOutput, "Failed to create user after exhausting all retries"), check.Equals, true)
	c.Check(strings.Contains(logOutput, "persistent conflict"), check.Equals, true)
	c.Check(strings.Contains(logOutput, "POST"), check.Equals, true)
	c.Check(strings.Contains(logOutput, "/scim/v2/Users"), check.Equals, true)
	c.Check(strings.Contains(logOutput, fmt.Sprintf("maxRetries=%d", MaxCreateRetries)), check.Equals, true)

	// Check that all retry attempts were logged
	retryCount := strings.Count(logOutput, "Retrying user creation")
	c.Check(retryCount, check.Equals, MaxCreateRetries)

	// Verify each retry attempt logs the underlying error
	persistentConflictCount := strings.Count(logOutput, "persistent conflict")
	// Should appear in each retry log + final failure log = MaxCreateRetries + 1
	expectedCount := MaxCreateRetries + 1
	c.Check(persistentConflictCount, check.Equals, expectedCount)
}

func newRequestWithAuth(method string, url string, body io.Reader, token string) *http.Request {
	req := httptest.NewRequest(method, url, body)
	req.Header.Set("Authorization", "Bearer "+token)
	return req
}

// Helper function for extracting elements of a prop.Resource.
func resourceValueAt(p *prop.Resource, keys ...string) interface{} {
	cursor := p.Navigator()
	if len(keys) == 0 {
		return p.Navigator().Current().Raw()
	}
	for _, key := range keys {
		cursor = cursor.Dot(key)
	}
	return cursor.Current().Raw()
}

// Mock service for testing retry logic
type mockCreateService struct {
	responses []mockResponse
	callCount int
}

type mockResponse struct {
	response *service.CreateResponse
	err      error
}

func (m *mockCreateService) Do(ctx context.Context, req *service.CreateRequest) (*service.CreateResponse, error) {
	if m.callCount >= len(m.responses) {
		return nil, fmt.Errorf("unexpected call %d", m.callCount)
	}

	resp := m.responses[m.callCount]
	m.callCount++
	return resp.response, resp.err
}

// Test helper to capture log output
func setupTestLogger() *bytes.Buffer {
	var buf bytes.Buffer
	logger := slog.New(slog.NewTextHandler(&buf, &slog.HandlerOptions{Level: slog.LevelDebug}))
	slog.SetDefault(logger)
	return &buf
}

func Test(t *testing.T) {
	// Disable standard library logging during tests.
	orig := slog.Default()
	slog.SetDefault(slog.New(slog.NewTextHandler(io.Discard, nil)))
	defer slog.SetDefault(orig)

	// Test with in-memory store manager
	storeManager, err := store.NewInMemoryStoreManager()
	if err != nil {
		t.Fatalf("failed to set up in-memory store manager: %v", err)
	}
	suite, err := NewApiSuite(storeManager)
	if err != nil {
		t.Fatalf("failed to set up test suite: %v", err)
	}
	_ = check.Suite(suite)
	_ = check.Suite(&CryptSuite{})
	_ = check.Suite(&minUidSuite{})
	_ = check.Suite(&FiltersSuite{})
	_ = check.Suite(&GroupFiltersSuite{})
	check.TestingT(t)
}
