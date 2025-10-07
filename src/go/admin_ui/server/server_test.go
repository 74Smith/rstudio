/*
 * server_test.go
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
package server

import (
	"fmt"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"

	"gopkg.in/check.v1"
)

type ServerSuite struct{}

func (s *ServerSuite) TestReadOnlyModeBlocksPostEndpoints(c *check.C) {
	// Create router in read-only mode
	router, err := newRouter(fmt.Sprintf("%s/%s", ConfigApiPathPrefix, ConfigApiVersion), true)
	c.Assert(err, check.IsNil)

	// Test that POST endpoints are blocked in read-only mode
	postEndpoints := []struct {
		path         string
		expectedCode int
	}{
		{fmt.Sprintf("%s/%s/values", ConfigApiPathPrefix, ConfigApiVersion), http.StatusMethodNotAllowed}, // 405 - GET exists, POST doesn't
		{fmt.Sprintf("%s/%s/validate", ConfigApiPathPrefix, ConfigApiVersion), http.StatusNotFound},       // 404 - no GET version exists
		{fmt.Sprintf("%s/%s/reload", ConfigApiPathPrefix, ConfigApiVersion), http.StatusNotFound},         // 404 - no GET version exists
	}

	for _, endpoint := range postEndpoints {
		req := httptest.NewRequest("POST", endpoint.path, strings.NewReader("{}"))
		rec := httptest.NewRecorder()
		router.ServeHTTP(rec, req)

		c.Check(rec.Code, check.Equals, endpoint.expectedCode,
			check.Commentf("POST %s should return %d in read-only mode", endpoint.path, endpoint.expectedCode))
	}
}

func (s *ServerSuite) TestReadOnlyModeAllowsGetEndpoints(c *check.C) {
	// Create router in read-only mode
	router, err := newRouter(fmt.Sprintf("%s/%s", ConfigApiPathPrefix, ConfigApiVersion), true)
	c.Assert(err, check.IsNil)

	// Test that GET endpoints are available in read-only mode
	getEndpoints := []string{
		fmt.Sprintf("%s/%s/schema", ConfigApiPathPrefix, ConfigApiVersion),
		fmt.Sprintf("%s/%s/values", ConfigApiPathPrefix, ConfigApiVersion),
	}

	for _, endpoint := range getEndpoints {
		req := httptest.NewRequest("GET", endpoint, nil)
		rec := httptest.NewRecorder()
		router.ServeHTTP(rec, req)

		// We expect these to not return 404 or 405 (they may return other errors due to missing config, but routes should exist)
		c.Check(rec.Code, check.Not(check.Equals), http.StatusNotFound,
			check.Commentf("GET %s should be available in read-only mode", endpoint))
		c.Check(rec.Code, check.Not(check.Equals), http.StatusMethodNotAllowed,
			check.Commentf("GET %s should be allowed in read-only mode", endpoint))
	}
}

func (s *ServerSuite) TestNormalModeAllowsAllEndpoints(c *check.C) {
	// Create router in normal (non-read-only) mode
	router, err := newRouter(fmt.Sprintf("%s/%s", ConfigApiPathPrefix, ConfigApiVersion), false)
	c.Assert(err, check.IsNil)

	// Test that all endpoints are available in normal mode
	testCases := []struct {
		method   string
		endpoint string
	}{
		{"GET", fmt.Sprintf("%s/%s/schema", ConfigApiPathPrefix, ConfigApiVersion)},
		{"GET", fmt.Sprintf("%s/%s/values", ConfigApiPathPrefix, ConfigApiVersion)},
		{"POST", fmt.Sprintf("%s/%s/values", ConfigApiPathPrefix, ConfigApiVersion)},
		{"POST", fmt.Sprintf("%s/%s/validate", ConfigApiPathPrefix, ConfigApiVersion)},
		{"POST", fmt.Sprintf("%s/%s/reload", ConfigApiPathPrefix, ConfigApiVersion)},
	}

	for _, tc := range testCases {
		body := ""
		if tc.method == "POST" {
			body = "{}"
		}
		req := httptest.NewRequest(tc.method, tc.endpoint, strings.NewReader(body))
		rec := httptest.NewRecorder()
		router.ServeHTTP(rec, req)

		// We expect these to not return 404 or 405 (they may return other errors due to missing config, but routes should exist)
		c.Check(rec.Code, check.Not(check.Equals), http.StatusNotFound,
			check.Commentf("%s %s should be available in normal mode", tc.method, tc.endpoint))
		c.Check(rec.Code, check.Not(check.Equals), http.StatusMethodNotAllowed,
			check.Commentf("%s %s should be allowed in normal mode", tc.method, tc.endpoint))
	}
}

func TestServer(t *testing.T) {
	_ = check.Suite(&ServerSuite{})
	check.TestingT(t)
}
