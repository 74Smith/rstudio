package api

import (
	"context"
	"fmt"
	"math/rand"
	"os"
	"os/exec"
	"os/user"
	"strconv"

	scimJson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/service/filter"
	store "github.com/rstudio/rstudio-pro/src/go/user_service/store"
	"gopkg.in/check.v1"
)

type FiltersSuite struct {
	filter filter.ByResource
	store  *store.UserStore
}

func (s *FiltersSuite) SetUpSuite(c *check.C) {
	options := &store.DBOptions{Provider: "memory"}
	var err error
	s.store, err = store.NewUserDB(options)
	c.Assert(err, check.IsNil)
	err = s.store.Bootstrap()
	c.Assert(err, check.IsNil)
	os.Setenv("WORKBENCH_NAMED_USER_LIMIT", "999")
	s.filter = WorkbenchFilter(s.store)
}

func (s *FiltersSuite) TearDownTest(c *check.C) {
	c.Assert(s.store.Clear(context.TODO()), check.IsNil)
}

func (s *FiltersSuite) TestFilter(c *check.C) {
	// Tests creating a basic user with only a userName for input
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com"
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
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "user2",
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
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/user2")
	c.Assert(user.Navigator().Dot(store.UserExtURI).Dot("admin").Current().Raw().(bool), check.Equals, true)

}

func (s *FiltersSuite) TestFilterRef(c *check.C) {
	// Tests Updating an existing user
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "user@example.com"
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.store.Insert(ctx, user)
	c.Assert(err, check.IsNil)

	// Update the user
	userJson = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "user2@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserId": 2000,
			"posixUserName": "user2",
			"homeDirectory": "/home/user2"
		}
	}`
	newUser := userFromJson(userJson)
	err = s.filter.FilterRef(ctx, newUser, user)
	c.Assert(err, check.IsNil)

	// check user values
	c.Assert(newUser.Navigator().Dot("userName").Current().Raw().(string), check.Equals, "user2@example.com")
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64), check.Equals, int64(2000))
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("posixUserName").Current().Raw().(string), check.Equals, "user2")
	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/user2")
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
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "` + randUserName + `"
		}
	}`
	ctx := context.Background()
	user := userFromJson(userJson)
	s.filter.Filter(ctx, user)
	s.store.Insert(ctx, user)

	newUserJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "` + randUserName + `@example.com"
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
		"userName": "` + randUserName + `@example.com"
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
		"userName": "user2@example.com"
	}`

	ctx := context.Background()
	user2 := userFromJson(user2Json)
	s.filter.Filter(ctx, user2)
	s.store.Insert(ctx, user2)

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
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"homeDirectory": "/home/user"
		}
	}`
	ctx := context.Background()
	user := userFromJson(userJson)
	s.filter.Filter(ctx, user)
	s.store.Insert(ctx, user)

	newUserJson := `{
		"id": "2",
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user2@example.com",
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
		"userName": "user@example.com"
	}`
	user2Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user2@example.com"
	}`
	ctx := context.Background()
	user1 := userFromJson(user1Json)
	user2 := userFromJson(user2Json)
	s.filter.Filter(ctx, user1)
	s.filter.Filter(ctx, user2)
	s.store.Insert(ctx, user1)
	s.store.Insert(ctx, user2)

	user2Json = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "2",
		"userName": "user2@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "user",
			"posixUserId": ` + strconv.Itoa(int(user2.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64))) + `,
			"homeDirectory": "/home/user2"
		}
	}`
	newUser := userFromJson(user2Json)
	err := s.filter.FilterRef(ctx, newUser, user2)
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
		"userName": "user@example.com"
	}`
	ctx := context.Background()
	user := userFromJson(userJson)
	s.filter.Filter(ctx, user)
	s.store.Insert(ctx, user)

	userJson = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "2",
		"userName": "user@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "` + randomUserName + `",
			"posixUserId": ` + strconv.Itoa(int(user.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64))) + `,
			"homeDirectory": "/home/user2"
		}
	}`
	newUser := userFromJson(userJson)
	err := s.filter.FilterRef(ctx, newUser, user)
	c.Assert(err, check.NotNil)

	// now try, but matching the uid of the existing user
	userJson = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "2",
		"userName": "user@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "` + randomUserName + `",
			"posixUserId": ` + strconv.Itoa(int(uid)) + `,
			"homeDirectory": "/home/user2"
		}
	}`
	newUser = userFromJson(userJson)
	err = s.filter.FilterRef(ctx, newUser, user)
	c.Assert(err, check.IsNil)
}

func (s *FiltersSuite) TestFilterRefDuplicatePosixUserId(c *check.C) {
	// Tests that a duplicate posixUserId is caught on update
	user1Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com"
	}`
	user2Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user2@example.com"
	}`
	ctx := context.Background()
	user1 := userFromJson(user1Json)
	user2 := userFromJson(user2Json)
	s.filter.Filter(ctx, user1)
	s.filter.Filter(ctx, user2)
	s.store.Insert(ctx, user1)
	s.store.Insert(ctx, user2)

	user2Json = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "2",
		"userName": "user2@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "user2",
			"posixUserId": ` + strconv.Itoa(int(user1.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64))) + `,
			"homeDirectory": "/home/user2"
		}
	}`
	newUser := userFromJson(user2Json)
	err := s.filter.FilterRef(ctx, newUser, user2)
	c.Assert(err, check.NotNil)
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
		"userName": "user@example.com"
	}`
	ctx := context.Background()
	user := userFromJson(userJson)
	s.filter.Filter(ctx, user)
	s.store.Insert(ctx, user)

	userJson = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "user@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "user",
			"posixUserId": ` + strconv.Itoa(int(uid)) + `,
			"homeDirectory": "/home/user"
		}
	}`
	newUser := userFromJson(userJson)
	err := s.filter.FilterRef(ctx, newUser, user)
	c.Assert(err, check.NotNil)

	// now try, but matching the posix username of the existing user
	userJson = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "user@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "user",
			"posixUserId": ` + strconv.Itoa(int(uid)+1) + `,
			"homeDirectory": "/home/user"
		}
	}`
	newUser = userFromJson(userJson)
	err = s.filter.FilterRef(ctx, newUser, user)
	c.Assert(err, check.IsNil)
}

func (s *FiltersSuite) TestFilterRefDuplicateHomeDirectory(c *check.C) {
	// Tests that a duplicate homeDirectory is caught on update
	user1Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com"
	}`
	user2Json := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user2@example.com"
	}`
	ctx := context.Background()
	user1 := userFromJson(user1Json)
	user2 := userFromJson(user2Json)
	s.filter.Filter(ctx, user1)
	s.filter.Filter(ctx, user2)
	s.store.Insert(ctx, user1)
	s.store.Insert(ctx, user2)

	user2Json = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "2",
		"userName": "user2@example.com",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "user2",
			"posixUserId": ` + strconv.Itoa(int(user2.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64))) + `,
			"homeDirectory": "/home/user"
		}
	}`
	newUser := userFromJson(user2Json)
	err := s.filter.FilterRef(ctx, newUser, user2)
	c.Assert(err, check.NotNil)
}

func (s *FiltersSuite) TestFilterRefShadowEntry(c *check.C) {
	// Tests that the shadow entry is updated correctly from the password
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "user@example.com",
		"password": "supersecret"
	}`
	user := userFromJson(userJson)
	ctx := context.Background()
	err := s.filter.Filter(ctx, user)
	c.Assert(err, check.IsNil)
	s.store.Insert(ctx, user)

	existingShadowPassword := user.Navigator().Dot(store.UserExtURI).Dot("shadowPassword").Current().Raw().(string)

	userJson = `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"id": "1",
		"userName": "user@example.com",
		"password": "supersecret2",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserId": ` + strconv.Itoa(int(user.Navigator().Dot(store.UserExtURI).Dot("posixUserId").Current().Raw().(int64))) + `,
			"posixUserName": "user",
			"homeDirectory": "/home/user"
		}
	}`
	newUser := userFromJson(userJson)
	err = s.filter.FilterRef(ctx, newUser, user)
	c.Assert(err, check.IsNil)

	c.Assert(newUser.Navigator().Dot(store.UserExtURI).Dot("shadowPassword").Current().Raw().(string), check.Not(check.Equals), existingShadowPassword)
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
