package api

import (
	"context"
	"fmt"
	"math/rand"
	"os"
	"os/exec"
	"os/user"
	"strconv"
	"time"

	scimJson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/service/filter"
	store "github.com/rstudio/rstudio-pro/src/go/user_service/store"
	"gopkg.in/check.v1"
)

type FiltersSuite struct {
	filter filter.ByResource
	mgr    *store.StoreManager
}

func (s *FiltersSuite) SetUpSuite(c *check.C) {
	var err error
	s.mgr, err = store.NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	err = s.mgr.InitializeSchema()
	c.Assert(err, check.IsNil)
	os.Setenv("WORKBENCH_NAMED_USER_LIMIT", "1")
	s.filter = UserFilter(s.mgr)
}

func (s *FiltersSuite) TearDownTest(c *check.C) {
	c.Assert(s.mgr.Clear(context.TODO()), check.IsNil)
}

func (s *FiltersSuite) TestFilter(c *check.C) {
	// Tests creating a basic user with only a userName for input
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)

	// check user values
	c.Assert(user.Navigator().Dot("userName").Current().Raw().(string), check.Equals, "user@example.com")
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64) >= 1000, check.Equals, true)
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Current().Raw().(string), check.Equals, "user")
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/user")
}

func (s *FiltersSuite) TestFilterNonDefaults(c *check.C) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "user2",
			"posixUserId": 1234,
			"homeDirectory": "/home/user2",
			"admin": true
		}
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)

	c.Assert(user.Navigator().Dot("userName").Current().Raw().(string), check.Equals, "user@example.com")
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Current().Raw().(string), check.Equals, "user2")
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64), check.Equals, int64(1234))
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/user2")
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("admin").Current().Raw().(bool), check.Equals, true)

}

func (s *FiltersSuite) TestFilterRef(c *check.C) {
	// Tests Updating an existing user
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "user@example.com",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.mgr.UserStore.Insert(ctx, user)
	c.Assert(err, check.IsNil)

	// Update the user
	userUpdate, err := s.mgr.UserStore.Get(ctx, "1", nil)
	c.Assert(err, check.IsNil)
	userUpdate.Navigator().Dot("userName").Replace("user2@example.com")
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Replace(2000)
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Replace("user2")
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Replace("/home/user2")
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)

	// check user values
	c.Assert(userUpdate.Navigator().Dot("userName").Current().Raw().(string), check.Equals, "user2@example.com")
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64), check.Equals, int64(2000))
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Current().Raw().(string), check.Equals, "user2")
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/user2")
}

func (s *FiltersSuite) TestFilterRefUpdatePosixUserId(c *check.C) {
	// Tests updating an existing user's posixUserId
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "user@example.com",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	err = s.mgr.UserStore.Insert(ctx, user)
	c.Assert(err, check.IsNil)

	// Update the user
	userUpdate := user.Clone()
	// Choose a high value, probably not in use
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Replace(20000)
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)
}

func (s *FiltersSuite) TestFilterMigrateExistingPosixUserInDb(c *check.C) {
	// Tests the "migration" of an existing local user

	// Creating a random local user
	randUserName, uidInt := randomUser(nil)
	// delete the user when the test is done
	defer func() {
		cmd := exec.Command("sudo", "userdel", "-r", randUserName)
		_ = cmd.Run()
	}()

	// Mimics a local user that has logged in to Workbench (userName == posixName)
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "` + randUserName + `",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "` + randUserName + `"
		}
	}`
	ctx := context.Background()
	user := userFromJson(userJson)
	s.filter.Filter(ctx, user)
	s.mgr.UserStore.Insert(ctx, user)

	newUserJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "` + randUserName + `@example.com",
		"active": true
	}`
	newUser := userFromJson(newUserJson)
	err := s.filter.Filter(ctx, newUser)
	c.Assert(err, check.IsNil)

	// verify user
	c.Assert(newUser.Navigator().Dot("userName").Current().Raw().(string), check.Equals, randUserName+"@example.com")
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64), check.Equals, int64(uidInt))
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Current().Raw().(string), check.Equals, randUserName)
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/"+randUserName)
}

func (s *FiltersSuite) TestFilterMigrateExistingPosixUserNotInDb(c *check.C) {
	// Tests the "migration" of an existing local user not present in the DB (mimics not having logged in)

	randUserName, uid := randomUser(nil)
	// delete the user when the test is done
	defer func() {
		cmd := exec.Command("sudo", "userdel", "-r", randUserName)
		_ = cmd.Run()
	}()

	newUserJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "` + randUserName + `@example.com",
		"active": true
	}`
	newUser := userFromJson(newUserJson)
	err := s.filter.Filter(context.Background(), newUser)
	c.Assert(err, check.IsNil)

	// verify user
	c.Assert(newUser.Navigator().Dot("userName").Current().Raw().(string), check.Equals, randUserName+"@example.com")
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64), check.Equals, uid)
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Current().Raw().(string), check.Equals, randUserName)
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/"+randUserName)
}

func (s *FiltersSuite) TestFilterMigrateExistingPosixUserDifferentUid(c *check.C) {
	// Tests the "migration" of an existing local user with a different UID

	randUserName, uid := randomUser(nil)
	// delete the user when the test is done
	defer func() {
		cmd := exec.Command("sudo", "userdel", "-r", randUserName)
		_ = cmd.Run()
	}()

	newUserJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "` + randUserName + `@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserId": ` + strconv.Itoa(int(uid)+1) + `
		}
	}`
	newUser := userFromJson(newUserJson)
	err := s.filter.Filter(context.Background(), newUser)
	c.Assert(err, check.NotNil)
}

func (s *FiltersSuite) TestFilterExistingPosixUserName(c *check.C) {
	// mimics a user that has been provisioned via SCIM
	user2Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"active": true,
		"userName": "user2@example.com"
	}`

	ctx := context.Background()
	user2 := userFromJson(user2Json)
	s.filter.Filter(ctx, user2)
	s.mgr.UserStore.Insert(ctx, user2)

	// Existing SCIM user (userName != posixName)
	newUserJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user3@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "user2"
		}
	}`
	newUser := userFromJson(newUserJson)
	err := s.filter.Filter(ctx, newUser)
	c.Assert(err, check.NotNil)
}

func (s *FiltersSuite) TestFilterExistingPosixUserId(c *check.C) {
	// Tests the creation of a new user where the requested posixUserId is already in use
	randUserName, uid := randomUser(nil)
	// delete the user when the test is done
	defer func() {
		cmd := exec.Command("sudo", "userdel", "-r", randUserName)
		_ = cmd.Run()
	}()

	newUserJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserId": ` + strconv.Itoa(int(uid)) + `
		}
	}`
	newUser := userFromJson(newUserJson)
	err := s.filter.Filter(context.Background(), newUser)
	c.Assert(err, check.NotNil)
}

func (s *FiltersSuite) TestFilterExistingHomeDirectory(c *check.C) {
	// Tests the creation of a new user where the requested homeDirectory is already in use
	userJson := `{
		"id": "1",
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"homeDirectory": "/home/user"
		}
	}`
	ctx := context.Background()
	user := userFromJson(userJson)
	s.filter.Filter(ctx, user)
	s.mgr.UserStore.Insert(ctx, user)

	newUserJson := `{
		"id": "2",
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user2@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"homeDirectory": "/home/user"
		}
	}`
	newUser := userFromJson(newUserJson)
	err := s.filter.Filter(ctx, newUser)
	c.Assert(err, check.NotNil)
}

func (s *FiltersSuite) TestFilterShadowEntry(c *check.C) {
	// Tests that the shadow entry is generated correctly from the password
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true,
		"password": "supersecret"
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)

	c.Assert(err, check.IsNil)
	shadow := user.Navigator().Dot(store.UserExtURI).Dot("shadowPassword").Current().Raw().(string)
	c.Assert(shadow, check.Matches, `^\$6\$.{16}\$.{86}$`)
}

func (s *FiltersSuite) TestFilterRefDuplicatePosixUserName(c *check.C) {
	// Tests that a duplicate posixUserName is caught on update
	user1Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true
	}`
	user2Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user2@example.com",
		"active": true
	}`
	ctx := context.Background()
	user1 := userFromJson(user1Json)
	user2 := userFromJson(user2Json)
	s.filter.Filter(ctx, user1)
	s.filter.Filter(ctx, user2)
	s.mgr.UserStore.Insert(ctx, user1)
	s.mgr.UserStore.Insert(ctx, user2)

	user2Update, err := s.mgr.UserStore.Get(ctx, "2", nil)
	c.Assert(err, check.IsNil)
	user2Update.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Replace("user")
	err = s.filter.FilterRef(ctx, user2Update, user2)
	c.Assert(err, check.NotNil)
}

func (s *FiltersSuite) TestFilterRefDuplicateLocalPosixUsername(c *check.C) {
	// Tests that a duplicate posixUserName is caught on update
	randomUserName, uid := randomUser(nil)
	// delete the user when the test is done
	defer func() {
		cmd := exec.Command("sudo", "userdel", "-r", randomUserName)
		_ = cmd.Run()
	}()

	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true
	}`
	ctx := context.Background()
	user := userFromJson(userJson)
	s.filter.Filter(ctx, user)
	s.mgr.UserStore.Insert(ctx, user)

	userUpdate, err := s.mgr.UserStore.Get(ctx, "1", nil)
	c.Assert(err, check.IsNil)
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Replace(randomUserName)
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.NotNil)

	// now try, but matching the uid of the existing user
	userUpdate, _ = s.mgr.UserStore.Get(ctx, "1", nil)
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Replace(int(uid))
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Replace(randomUserName)
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)
}

func (s *FiltersSuite) TestFilterRefDuplicateLocalPosixUserId(c *check.C) {
	// Tests that a duplicate posixUserId is caught on update
	randomUserName, uid := randomUser(nil)
	// delete the user when the test is done
	defer func() {
		cmd := exec.Command("sudo", "userdel", "-r", randomUserName)
		_ = cmd.Run()
	}()

	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true
	}`
	ctx := context.Background()
	user := userFromJson(userJson)
	s.filter.Filter(ctx, user)
	s.mgr.UserStore.Insert(ctx, user)

	userUpdate, _ := s.mgr.UserStore.Get(ctx, "1", nil)
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Replace(int(uid))
	err := s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.NotNil)

	// now try, but matching the posix username of the existing user
	userUpdate, _ = s.mgr.UserStore.Get(ctx, "1", nil)
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Replace(randomUserName)
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Replace(int(uid))
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)
}

func (s *FiltersSuite) TestFilterRefDuplicateHomeDirectory(c *check.C) {
	// Tests that a duplicate homeDirectory is caught on update
	user1Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true
	}`
	user2Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user2@example.com",
		"active": true
	}`
	ctx := context.Background()
	user1 := userFromJson(user1Json)
	user2 := userFromJson(user2Json)
	s.filter.Filter(ctx, user1)
	s.filter.Filter(ctx, user2)
	s.mgr.UserStore.Insert(ctx, user1)
	s.mgr.UserStore.Insert(ctx, user2)

	user2Update, _ := s.mgr.UserStore.Get(ctx, "2", nil)
	user2Update.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Replace("/home/user")
	err := s.filter.FilterRef(ctx, user2Update, user2)
	c.Assert(err, check.NotNil)
}

func (s *FiltersSuite) TestFilterRefShadowEntry(c *check.C) {
	// Tests that the shadow entry is updated correctly from the password
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"active": true,
		"password": "supersecret"
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	existingShadowPassword := user.Navigator().Dot(store.UserExtURI).Dot("shadowPassword").Current().Raw().(string)

	userUpdate, _ := s.mgr.UserStore.Get(ctx, "1", nil)
	userUpdate.Navigator().Dot("password").Replace("newpassword")
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)

	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("shadowPassword").Current().Raw().(string), check.Not(check.Equals), existingShadowPassword)
}

func (s *FiltersSuite) TestFilterCanCreatePastLicenseLimit(c *check.C) {
	// Tests that a user is created with active = true and is not locked
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	// verify user
	c.Assert(user.Navigator().Dot("userName").Current().Raw().(string), check.Equals, "test.user@okta.local")
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, false)

	// Create another user to surpass the license
	userJson = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user2@okta.local",
		"active": true
	}`
	user = userFromJson(userJson)
	err = s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	// verify user
	c.Assert(user.Navigator().Dot("userName").Current().Raw().(string), check.Equals, "test.user2@okta.local")
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, false)
}

func (s *FiltersSuite) TestFilterRefUpdateActiveFalseSetsLocked(c *check.C) {
	// Tests that a user is auto-locked when active is set to false
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, false)

	userUpdate, _ := s.mgr.UserStore.Get(ctx, "1", nil)
	userUpdate.Navigator().Dot("active").Replace(false)
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)

	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, true)
}

func (s *FiltersSuite) TestFilterRefUpdateActiveTrueUnlocksUserNoSignIn(c *check.C) {
	// Tests that a user is unlocked when active is set to true and the user has never signed in
	// First create a user so that the license limit is reached
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	user2Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user2@okta.local",
		"active": false
	}`
	user2 := userFromJson(user2Json)
	err = s.filter.Filter(ctx, user2)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user2)

	c.Assert(user2.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, true)

	user2Update, _ := s.mgr.UserStore.Get(ctx, "2", nil)
	user2Update.Navigator().Dot("active").Replace(true)
	err = s.filter.FilterRef(ctx, user2Update, user2)
	c.Assert(err, check.IsNil)

	c.Assert(user2Update.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, false)
}

func (s *FiltersSuite) TestFilterRefUpdateActiveTrueUnlocksUserSignIn(c *check.C) {
	// Tests that a user is auto-unlocked when active is set to true and the user is considered active but the license limit is not reached
	// create an ISO 8601 date string for the current date
	now := time.Now().UTC()
	nowString := now.Format("2006-01-02T15:04:05.000000Z")

	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user@okta.local",
		"active": false
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, true)
	s.mgr.UserStore.Insert(ctx, user)

	userUpdateLastSignIn, _ := s.mgr.UserStore.Get(ctx, "1", nil)
	userUpdateLastSignIn.Navigator().Dot(store.UserExtURI).Dot("lastSignIn").Replace(nowString)
	s.mgr.UserStore.Replace(ctx, user, userUpdateLastSignIn)

	userUpdate, _ := s.mgr.UserStore.Get(ctx, "1", nil)
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("lastSignIn").Current().Raw().(string), check.Equals, nowString)
	userUpdate.Navigator().Dot("active").Replace(true)
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)

	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, false)
}

func (s *FiltersSuite) TestFilterRefUpdateActiveTrueDoesNotUnlockUser(c *check.C) {
	// Tests that a user is auto-locked when active is set to true but the license limit is reached
	// First create a user so that the license limit is reached
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	now := time.Now().UTC()
	nowString := now.Format("2006-01-02T15:04:05.000000Z")

	user2Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user2@okta.local",
		"active": false
	}`
	user2 := userFromJson(user2Json)
	err = s.filter.Filter(ctx, user2)
	c.Assert(err, check.IsNil)
	c.Assert(user2.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, true)
	s.mgr.UserStore.Insert(ctx, user2)
	user1UpdateLastSignIn, _ := s.mgr.UserStore.Get(ctx, "1", nil)
	user1UpdateLastSignIn.Navigator().Dot(store.UserExtURI).Dot("lastSignIn").Replace(nowString)
	s.mgr.UserStore.Replace(ctx, user, user1UpdateLastSignIn)
	user2UpdateLastSignIn, _ := s.mgr.UserStore.Get(ctx, "2", nil)
	user2UpdateLastSignIn.Navigator().Dot(store.UserExtURI).Dot("lastSignIn").Replace(nowString)
	s.mgr.UserStore.Replace(ctx, user2, user2UpdateLastSignIn)

	user2Update, _ := s.mgr.UserStore.Get(ctx, "2", nil)
	c.Assert(user2Update.Navigator().Dot(store.UserExtURI).Dot("lastSignIn").Current().Raw().(string), check.Equals, nowString)
	user2Update.Navigator().Dot("active").Replace(true)
	err = s.filter.FilterRef(ctx, user2Update, user2)
	c.Assert(err, check.IsNil)

	c.Assert(user2Update.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, true)
	c.Assert(user2Update.Navigator().Dot("active").Current().Raw().(bool), check.Equals, true)
}

func (s *FiltersSuite) TestFilterRefUpdateMissingPosixUserId(c *check.C) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	userId := user.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	userUpdate := user.Clone()
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Delete()
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64), check.Equals, userId)
}

func (s *FiltersSuite) TestFilterRefUpdateMissingPosixUserName(c *check.C) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	posixUserName := user.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Current().Raw().(string)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	userUpdate := user.Clone()
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Delete()
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Current().Raw().(string), check.Equals, posixUserName)
}

func (s *FiltersSuite) TestFilterRefUpdateMissingHomeDirectory(c *check.C) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	homeDirectory := user.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	userUpdate := user.Clone()
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Delete()
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, homeDirectory)
}

func (s *FiltersSuite) TestFilterRefUpdateMissingLocked(c *check.C) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	s.mgr.UserStore.Insert(ctx, user)

	userUpdate := user.Clone()
	userUpdate.Navigator().Dot(store.UserExtURI).Dot("locked").Delete()
	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("locked").Current().Raw().(bool), check.Equals, false)
}

func (s *FiltersSuite) TestFilterRefUpdateNoHomeDirectory(c *check.C) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "test.user@okta.local",
		"active": true
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	user.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Delete()
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().IsUnassigned(), check.Equals, true)
	userUpdate := user.Clone()
	err = s.mgr.UserStore.Insert(ctx, user)
	c.Assert(err, check.IsNil)

	err = s.filter.FilterRef(ctx, userUpdate, user)
	c.Assert(err, check.IsNil)
	c.Assert(userUpdate.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/test.user")
}

func userFromJson(userJson string) *prop.Resource {
	user := prop.NewResource(store.UserResourceType())
	err := scimJson.Deserialize([]byte(userJson), user)
	if err != nil {
		panic(err)
	}
	return user
}

func randomUser(uid *int64) (string, int64) {
	randomInt := rand.Intn(10000)
	randUserName := fmt.Sprintf("user%d", randomInt)
	var cmd *exec.Cmd
	if uid != nil {
		cmd = exec.Command("sudo", "useradd", "-m", randUserName, "-u", strconv.Itoa(int(*uid)))
	} else {
		cmd = exec.Command("sudo", "useradd", "-m", randUserName)
	}
	err := cmd.Run()
	if err != nil {
		panic(err)
	}
	u, err := user.Lookup(randUserName)
	if err != nil {
		panic(err)
	}
	uidInt, err := strconv.Atoi(u.Uid)
	if err != nil {
		panic(err)
	}
	return randUserName, int64(uidInt)
}

func (s *FiltersSuite) TestFilterUserUidCollidesWithExistingGroupGid(c *check.C) {
	// First, create a group with a unique name to avoid system conflicts
	groupJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Test Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "collisiontestgroup"
		}
	}`
	group := groupFromJson(groupJson)
	groupFilter := GroupFilter(s.mgr)
	err := groupFilter.Filter(context.TODO(), group)
	c.Assert(err, check.IsNil)
	err = s.mgr.GroupStore.Insert(context.TODO(), group)
	c.Assert(err, check.IsNil)

	// Get the actual assigned posixGroupId from the group
	groupNav := group.Navigator()
	c.Assert(groupNav.Dot(store.GroupExtURI).HasError(), check.Equals, false)
	c.Assert(groupNav.Dot("posixGroupId").HasError(), check.Equals, false)
	groupGid := int(groupNav.Current().Raw().(int64))
	groupNav.Retract()

	// Now try to create a user with the same UID as the group's GID
	userJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:User",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
		],
		"userName": "conflictuser@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "conflictuser",
			"posixUserId": ` + fmt.Sprintf("%d", groupGid) + `
		}
	}`
	user := userFromJson(userJson)
	err = s.filter.Filter(context.TODO(), user)
	// The collision check should prevent this
	c.Assert(err, check.NotNil)
	c.Assert(err.Error(), check.Matches, ".*conflicts with existing group.*")
}

func (s *FiltersSuite) TestFilterUserNameCollidesWithExistingGroupName(c *check.C) {
	// First, create a group with a specific posix group name
	groupJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Shared Name Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "shared_name"
		}
	}`
	group := groupFromJson(groupJson)
	groupFilter := GroupFilter(s.mgr)
	err := groupFilter.Filter(context.TODO(), group)
	c.Assert(err, check.IsNil)
	err = s.mgr.GroupStore.Insert(context.TODO(), group)
	c.Assert(err, check.IsNil)

	// Now try to create a user with the same posix name as the group
	userJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:User",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
		],
		"userName": "user@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "shared_name"
		}
	}`
	user := userFromJson(userJson)
	err = s.filter.Filter(context.TODO(), user)
	// The collision check should prevent this
	c.Assert(err, check.NotNil)
	c.Assert(err.Error(), check.Matches, ".*conflicts with existing group.*")
}

func (s *FiltersSuite) TestFilterUserAutoAssignUidAvoidGroupGid(c *check.C) {
	// First create a user to see what the next UID would be
	userJson1 := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:User"
		],
		"userName": "user1@example.com",
		"active": true
	}`
	user1 := userFromJson(userJson1)
	err := s.filter.Filter(context.TODO(), user1)
	c.Assert(err, check.IsNil)
	firstUid := user1.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64)
	err = s.mgr.UserStore.Insert(context.TODO(), user1)
	c.Assert(err, check.IsNil)

	// Now create a group with the GID that would be the next auto-assigned UID
	nextUid := firstUid + 1
	groupJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Blocking Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "blocking_group",
			"posixGroupId": ` + fmt.Sprintf("%d", nextUid) + `
		}
	}`
	group := groupFromJson(groupJson)
	groupFilter := GroupFilter(s.mgr)
	err = groupFilter.Filter(context.TODO(), group)
	c.Assert(err, check.IsNil)
	err = s.mgr.GroupStore.Insert(context.TODO(), group)
	c.Assert(err, check.IsNil)

	// Now create another user without specifying a UID - it should skip the blocked UID
	userJson2 := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:User"
		],
		"userName": "user2@example.com",
		"active": true
	}`
	user2 := userFromJson(userJson2)
	err = s.filter.Filter(context.TODO(), user2)
	c.Assert(err, check.IsNil)

	// Check that the auto-assigned UID skipped the blocked UID
	assignedUid := user2.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64)
	c.Assert(assignedUid > nextUid, check.Equals, true, check.Commentf("UID should be auto-assigned to avoid group GID collision, expected > %d, got %d", nextUid, assignedUid))
}
