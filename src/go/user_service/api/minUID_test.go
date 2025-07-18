package api

import (
	"context"
	"io"
	"net/http/httptest"
	"os"
	"strings"

	scimjson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/spec"
	"gopkg.in/check.v1"

	"github.com/rstudio/rstudio-pro/src/go/user_service/store"
)

type minUidSuite struct {
	storeManager *store.StoreManager
}

func (s *minUidSuite) SetUpSuite(c *check.C) {
	storeManager, err := store.NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	err = storeManager.InitializeSchema()
	c.Assert(err, check.IsNil)
	s.storeManager = storeManager
}

func (s *minUidSuite) TearDownTest(c *check.C) {
	// Clear the database between tests to ensure isolation
	c.Assert(s.storeManager.UserStore.Clear(context.TODO()), check.IsNil)
	c.Assert(s.storeManager.GroupStore.Clear(context.TODO()), check.IsNil)
	// Clear any environment variables
	os.Unsetenv("WORKBENCH_MIN_USER_ID")
}

func (s *minUidSuite) createUserWithMinUid(c *check.C, minUid string, userName string) int {
	if minUid != "" {
		os.Setenv("WORKBENCH_MIN_USER_ID", minUid)
	}

	cfg := NewConfig()
	cfg.WithToken("token", TokenScope{IsReadOnly: false, HasRootAccess: false})
	router, err := NewRouterWithConfig(s.storeManager, cfg)
	c.Assert(err, check.IsNil)

	postBody := getPostBody(userName)
	req := newRequestWithAuth("POST", "http://localhost"+BaseUri+"/Users", strings.NewReader(postBody), "token")
	res := httptest.NewRecorder()
	router.ServeHTTP(res, req)

	c.Assert(res.Result().StatusCode, check.Equals, 201)
	c.Assert(res.Result().Header.Get("content-type"), check.Equals, spec.ApplicationScimJson)

	body, _ := io.ReadAll(res.Result().Body)
	user := prop.NewResource(store.UserResourceType())
	err = scimjson.Deserialize(body, user)
	c.Assert(err, check.IsNil)

	userNav := user.Navigator()
	c.Assert(userNav.Dot(store.UserExtURI).HasError(), check.Equals, false)
	c.Assert(userNav.Dot("posixUserId").HasError(), check.Equals, false)
	c.Assert(userNav.Current().IsUnassigned(), check.Equals, false)

	return int(userNav.Current().Raw().(int64))
}

func (s *minUidSuite) TestDefaultMinUid(c *check.C) {
	// When min uid is not set, should use default (>= 1000) and avoid conflicts
	userId := s.createUserWithMinUid(c, "", "user1")
	c.Assert(userId >= 1000, check.Equals, true, check.Commentf("UID should be >= 1000, got %d", userId))
}

func (s *minUidSuite) TestSetMinUidToDefault(c *check.C) {
	// When min uid is set to 1000, should find next available after 1000
	userId := s.createUserWithMinUid(c, "1000", "user2")
	c.Assert(userId >= 1000, check.Equals, true, check.Commentf("UID should be >= 1000, got %d", userId))
}

func (s *minUidSuite) TestIncrementalAssignment(c *check.C) {
	// Create first user
	user1Id := s.createUserWithMinUid(c, "", "user1")
	c.Assert(user1Id >= 1000, check.Equals, true)

	// Create second user - should get next available UID
	user2Id := s.createUserWithMinUid(c, "", "user2")
	c.Assert(user2Id > user1Id, check.Equals, true, check.Commentf("Second user UID (%d) should be greater than first (%d)", user2Id, user1Id))
}

func (s *minUidSuite) TestInvalidMinUidString(c *check.C) {
	// When min uid is set to invalid string, should use default
	userId := s.createUserWithMinUid(c, "Not a num", "user3")
	c.Assert(userId >= 1000, check.Equals, true, check.Commentf("UID should be >= 1000, got %d", userId))
}

func (s *minUidSuite) TestSpecificMinUid(c *check.C) {
	// When min uid is set to 5000, should use that value if available
	userId := s.createUserWithMinUid(c, "5000", "user4")
	c.Assert(userId >= 5000, check.Equals, true, check.Commentf("UID should be >= 5000, got %d", userId))
}

func (s *minUidSuite) TestSequentialAssignmentFromSpecificMinUid(c *check.C) {
	// Create first user with min uid 5000
	user1Id := s.createUserWithMinUid(c, "5000", "user1")
	c.Assert(user1Id >= 5000, check.Equals, true)

	// Create second user with same min uid - should get next available
	user2Id := s.createUserWithMinUid(c, "5000", "user2")
	c.Assert(user2Id > user1Id, check.Equals, true, check.Commentf("Second user UID (%d) should be greater than first (%d)", user2Id, user1Id))
}

func (s *minUidSuite) TestInvalidNegativeMinUid(c *check.C) {
	// When min uid is set to negative value, should use default
	userId := s.createUserWithMinUid(c, "-1", "user5")
	c.Assert(userId >= 1000, check.Equals, true, check.Commentf("UID should be >= 1000, got %d", userId))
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
