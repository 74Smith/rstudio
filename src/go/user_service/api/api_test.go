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
	"encoding/json"
	"fmt"
	"io"
	"log/slog"
	"net/http"
	"net/http/httptest"
	"os"
	"strings"
	"testing"

	"github.com/imulab/go-scim/pkg/v2/db"
	scimjson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/service"
	"github.com/imulab/go-scim/pkg/v2/spec"
	"github.com/julienschmidt/httprouter"
	"gopkg.in/check.v1"

	"github.com/rstudio/rstudio-pro/src/go/user_service/store"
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
}

func NewApiSuite(userDB db.DB) (*ApiSuite, error) {
	router, err := NewRouter(userDB)
	os.Setenv("WORKBENCH_NAMED_USER_LIMIT", "999")
	return &ApiSuite{router, "", nil}, err
}

func (suite *ApiSuite) SetUpSuite(c *check.C) {
	// Create a sample user so we can test PUT, DELETE, and PATCH methods
	// without relying on the side effects from other tests.
	postBody := `{
  "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
  "userName": "user1@example.com",
  "emails": [{
      "primary": true,
      "value": "user1@example.com",
      "type": "work"
  }]
}`
	req := httptest.NewRequest("POST", "http://localhost"+BaseUri+"/Users",
		strings.NewReader(postBody))
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 201)
	bytes, _ := io.ReadAll(res.Result().Body)
	suite.Resource = prop.NewResource(store.UserResourceType())
	err := scimjson.Deserialize(bytes, suite.Resource)
	c.Assert(err, check.IsNil)
	c.Assert(suite.Resource.ResourceType(), check.DeepEquals,
		store.UserResourceType())
	suite.SampleId = resourceValueAt(suite.Resource, "id").(string)
}

func (suite *ApiSuite) TearDownSuite(c *check.C) {
	req := httptest.NewRequest("DELETE",
		fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", suite.SampleId), nil)
	res := httptest.NewRecorder()
	suite.Router.ServeHTTP(res, req)
	c.Assert(res.Result().StatusCode, check.Equals, 204)
}

func (suite *ApiSuite) TestConfiguration(c *check.C) {
	var out spec.ServiceProviderConfig
	cfg := NewConfig()
	cfg.WithAuthSchemes(OAuthBearerAuthScheme)
	router, err := NewRouterWithConfig(db.Memory(), cfg)
	c.Assert(err, check.IsNil)
	req := httptest.NewRequest("GET",
		"http://localhost"+BaseUri+"/ServiceProviderConfig", nil)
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
	req := httptest.NewRequest("GET", "http://localhost"+BaseUri+"/ResourceTypes", nil)
	res := httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	json.NewDecoder(res.Result().Body).Decode(&list)
	c.Check(list.TotalResults, check.Equals, 1)
	c.Check(list.Resources, check.HasLen, 1)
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
	req = httptest.NewRequest("GET", "http://localhost"+BaseUri+"/Users/1000", nil)
	res = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	json.NewDecoder(res.Result().Body).Decode(&e)
	c.Check(res.Result().StatusCode, check.Equals, 404)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	c.Check(e.ScimType, check.Equals, spec.ErrNotFound.Type)
	req = httptest.NewRequest("GET",
		"http://localhost"+BaseUri+"/Users?startIndex=1&count=100", nil)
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
	req = httptest.NewRequest("GET", "http://localhost"+BaseUri+"/Users", nil)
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
	req = httptest.NewRequest("POST", "http://localhost"+BaseUri+"/Users",
		strings.NewReader(postBody))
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

	req = httptest.NewRequest("PUT",
		fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", id), bytes.NewReader(putBody))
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
	req = httptest.NewRequest("PATCH",
		fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", id),
		strings.NewReader(patchBody))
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
	req := httptest.NewRequest("GET",
		"http://localhost"+BaseUri+"/Users?startIndex=a&count=100", nil)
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

	req = httptest.NewRequest("POST", "http://localhost"+BaseUri+"/Users", errReader{})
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
	req = httptest.NewRequest("POST", "http://localhost"+BaseUri+"/Users",
		strings.NewReader(postBody))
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

	req = httptest.NewRequest("PUT",
		fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", suite.SampleId),
		bytes.NewReader(putBody))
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
	req = httptest.NewRequest("PATCH",
		fmt.Sprintf("http://localhost"+BaseUri+"/Users/%s", suite.SampleId),
		strings.NewReader(patchBody))
	res.internal = httptest.NewRecorder()

	suite.Router.ServeHTTP(res, req)
	c.Check(res.Result().StatusCode, check.Equals, 200)
	c.Check(res.Result().Header.Get("content-type"), check.Equals,
		spec.ApplicationScimJson)
	body, _ = io.ReadAll(res.Result().Body)
	c.Check(body, check.HasLen, 0)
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

func Test(t *testing.T) {
	// Disable standard library logging during tests.
	orig := slog.Default()
	slog.SetDefault(slog.New(slog.NewTextHandler(io.Discard, nil)))
	defer slog.SetDefault(orig)
	suite, err := NewApiSuite(db.Memory())
	if err != nil {
		t.Fatalf("failed to set up test suite: %v", err)
	}
	_ = check.Suite(suite)
	options := &store.DBOptions{Provider: "memory"}
	sql, err := store.NewUserDB(options)
	if err != nil {
		t.Fatalf("failed to set up sqlite database: %v", err)
	}
	if err = sql.Bootstrap(); err != nil {
		t.Fatalf("failed to bootstrap sqlite database: %v", err)
	}
	suite, err = NewApiSuite(sql)
	if err != nil {
		t.Fatalf("failed to set up test suite: %v", err)
	}
	_ = check.Suite(suite)
	_ = check.Suite(&CryptSuite{})
	_ = check.Suite(&minUidSuite{})
	_ = check.Suite(&FiltersSuite{})
	check.TestingT(t)
}
