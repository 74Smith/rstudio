package api

import (
	"io"
	"net/http/httptest"
	"os"
	"strings"

	scimjson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/spec"
	"gopkg.in/check.v1"

	"github.com/rstudio/rstudio-pro/src/go/user_service/store"
	"github.com/rstudio/rstudio-pro/src/go/common"
)

type minUidSuite struct {
	db *store.UserStore
}

func (s *minUidSuite) SetUpSuite(c *check.C) {
	options := &common.DBOptions{Provider: "memory"}
	sql, err := store.NewUserDB(options)
	c.Assert(err, check.IsNil)
	err = sql.Bootstrap()
	c.Assert(err, check.IsNil)
	s.db = sql
}

var startUidTestCases = []struct {
	name        string
	startUid    string
	expectedUid int
	postBody    string
}{
	{"When min uid is not set, default value is used", "", 1000, getPostBody("user1")},
	{"When min uid is set to default, next available value is used", "1000", 1001, getPostBody("user2")},
	{"When min uid is not set, next available value is used", "", 1002, getPostBody("user3")},
	{"When min uid is set to invalid string, next available value is used", "Not a num", 1003, getPostBody("user4")},
	{"When min uid is set, its value is used", "5000", 5000, getPostBody("user5")},
	{"When min uid is set, next available value is used", "5000", 5001, getPostBody("user6")},
	{"When min uid is set to invalid num, next available value is used", "-1", 5002, getPostBody("user7")},
}

func (s *minUidSuite) TestFilters(c *check.C) {
	defer func() {
		os.Unsetenv("WORKBENCH_MIN_USER_ID")
	}()
	for _, tc := range startUidTestCases {
		os.Setenv("WORKBENCH_MIN_USER_ID", tc.startUid)
		cfg := NewConfig()
		cfg.WithToken("token", TokenScope{IsReadOnly: false, HasRootAccess: false})
		router, err := NewRouterWithConfig(s.db, cfg)
		c.Assert(err, check.IsNil, check.Commentf("test case %s", tc.name))

		req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(tc.postBody), "token")
		res := httptest.NewRecorder()
		router.ServeHTTP(res, req)

		c.Assert(res.Result().StatusCode, check.Equals, 201,
			check.Commentf("test case %s", tc.name))
		c.Assert(res.Result().Header.Get("content-type"), check.Equals, spec.ApplicationScimJson,
			check.Commentf("test case %s", tc.name))

		body, _ := io.ReadAll(res.Result().Body)
		user := prop.NewResource(store.UserResourceType())
		err = scimjson.Deserialize(body, user)
		c.Assert(err, check.IsNil, check.Commentf("test case %s", tc.name))
		c.Assert(user.ResourceType(), check.DeepEquals, store.UserResourceType(),
			check.Commentf("test case %s", tc.name))

		userNav := user.Navigator()
		c.Assert(userNav.Dot(store.UserExtURI).HasError(), check.Equals, false,
			check.Commentf("test case %s", tc.name))
		c.Assert(userNav.Dot("posixUserId").HasError(), check.Equals, false,
			check.Commentf("test case %s", tc.name))
		c.Assert(userNav.Current().IsUnassigned(), check.Equals, false,
			check.Commentf("test case %s", tc.name))

		userId := int(userNav.Current().Raw().(int64))
		c.Assert(userId, check.Equals, tc.expectedUid,
			check.Commentf("test case %s", tc.name))
	}
}

func getPostBody(userName string) string {
	return `
    {
        "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
        "userName": "` + userName + `",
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
    }
    `
}
