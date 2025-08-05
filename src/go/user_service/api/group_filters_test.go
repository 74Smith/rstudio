package api

import (
	"context"
	"fmt"

	scimJson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/service/filter"
	store "github.com/rstudio/rstudio-pro/src/go/user_service/store"
	"gopkg.in/check.v1"
)

type GroupFiltersSuite struct {
	filter filter.ByResource
	mgr    *store.StoreManager
}

func (s *GroupFiltersSuite) SetUpSuite(c *check.C) {
	var err error
	s.mgr, err = store.NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	err = s.mgr.InitializeSchema()
	c.Assert(err, check.IsNil)
	s.filter = GroupFilter(s.mgr)
}

func (s *GroupFiltersSuite) SetUpTest(c *check.C) {
	// Clear all data between tests to ensure clean state
	err := s.mgr.UserStore.Clear(context.TODO())
	c.Assert(err, check.IsNil)
	err = s.mgr.GroupStore.Clear(context.TODO())
	c.Assert(err, check.IsNil)
}

func (s *GroupFiltersSuite) TearDownSuite(c *check.C) {
	err := s.mgr.Close()
	c.Assert(err, check.IsNil)
}

func (s *GroupFiltersSuite) TestGroupFilter(c *check.C) {
	// Tests creating a basic group with only a displayName for input
	groupJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": "Test Group"
	}`
	group := groupFromJson(groupJson)
	err := s.filter.Filter(context.TODO(), group)
	c.Assert(err, check.IsNil)

	// Check that posixGroupId was assigned
	groupNav := group.Navigator()
	c.Assert(groupNav.Dot(store.GroupExtURI).HasError(), check.Equals, false)
	c.Assert(groupNav.Dot("posixGroupId").HasError(), check.Equals, false)
	c.Assert(groupNav.Current().IsUnassigned(), check.Equals, false)
	groupId := int(groupNav.Current().Raw().(int64))
	c.Assert(groupId, check.Not(check.Equals), 0)
	groupNav.Retract()

	// Check that posixGroupName was assigned based on displayName
	c.Assert(groupNav.Dot("posixGroupName").HasError(), check.Equals, false)
	c.Assert(groupNav.Current().IsUnassigned(), check.Equals, false)
	posixName := groupNav.Current().Raw().(string)
	c.Assert(posixName, check.Equals, "test_group") // coerced from "Test Group"
}

func (s *GroupFiltersSuite) TestGroupFilterNonDefaults(c *check.C) {
	// Tests creating a group with specific posixGroupId and posixGroupName
	groupJson := `{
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
	group := groupFromJson(groupJson)
	err := s.filter.Filter(context.TODO(), group)
	c.Assert(err, check.IsNil)

	// Check that the provided values were kept
	groupNav := group.Navigator()
	c.Assert(groupNav.Dot(store.GroupExtURI).HasError(), check.Equals, false)
	c.Assert(groupNav.Dot("posixGroupId").HasError(), check.Equals, false)
	groupId := int(groupNav.Current().Raw().(int64))
	c.Assert(groupId, check.Equals, 5000)
	groupNav.Retract()

	c.Assert(groupNav.Dot("posixGroupName").HasError(), check.Equals, false)
	posixName := groupNav.Current().Raw().(string)
	c.Assert(posixName, check.Equals, "custom_group")
}

func (s *GroupFiltersSuite) TestGroupFilterRef(c *check.C) {
	// Test updating a group
	originalJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Original Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupId": 1500,
			"posixGroupName": "original_group"
		}
	}`
	original := groupFromJson(originalJson)
	err := s.filter.Filter(context.TODO(), original)
	c.Assert(err, check.IsNil)

	updatedJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Updated Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupId": 1501,
			"posixGroupName": "updated_group"
		}
	}`
	updated := groupFromJson(updatedJson)
	err = s.filter.FilterRef(context.TODO(), updated, original)
	c.Assert(err, check.IsNil)
}

func (s *GroupFiltersSuite) TestGroupFilterExistingPosixGroupName(c *check.C) {
	// Create first group
	group1Json := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "First Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "shared_name"
		}
	}`
	group1 := groupFromJson(group1Json)
	err := s.filter.Filter(context.TODO(), group1)
	c.Assert(err, check.IsNil)
	err = s.mgr.GroupStore.Insert(context.TODO(), group1)
	c.Assert(err, check.IsNil)

	// Try to create second group with same posixGroupName
	group2Json := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Second Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "shared_name"
		}
	}`
	group2 := groupFromJson(group2Json)
	err = s.filter.Filter(context.TODO(), group2)
	c.Assert(err, check.NotNil)
	c.Assert(err.Error(), check.Matches, ".*posixGroupName.*already taken.*")
}

func (s *GroupFiltersSuite) TestGroupFilterExistingPosixGroupId(c *check.C) {
	// Create first group
	group1Json := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "First Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupId": 6000,
			"posixGroupName": "first_group"
		}
	}`
	group1 := groupFromJson(group1Json)
	err := s.filter.Filter(context.TODO(), group1)
	c.Assert(err, check.IsNil)
	err = s.mgr.GroupStore.Insert(context.TODO(), group1)
	c.Assert(err, check.IsNil)

	// Try to create second group with same posixGroupId
	group2Json := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Second Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupId": 6000,
			"posixGroupName": "second_group"
		}
	}`
	group2 := groupFromJson(group2Json)
	err = s.filter.Filter(context.TODO(), group2)
	// This should fail during gidForGroup check
	c.Assert(err, check.NotNil)
}

func (s *GroupFiltersSuite) TestGroupFilterUserNameCollision(c *check.C) {
	// First, let's create a user with a specific posixUserName
	userJson := `{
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
	user := userFromJson(userJson)
	userFilter := UserFilter(s.mgr)
	err := userFilter.Filter(context.TODO(), user)
	c.Assert(err, check.IsNil)
	err = s.mgr.UserStore.Insert(context.TODO(), user)
	c.Assert(err, check.IsNil)

	// Now try to create a group with the same posix name
	groupJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Collision Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "collision_name"
		}
	}`
	group := groupFromJson(groupJson)
	err = s.filter.Filter(context.TODO(), group)
	// The collision check is now implemented
	c.Assert(err, check.NotNil)
	c.Assert(err.Error(), check.Matches, ".*conflicts with existing user.*")
}

func (s *GroupFiltersSuite) TestGroupFilterGidCollidesWithExistingUserUid(c *check.C) {
	// First, create a user with a unique name to avoid system user conflicts
	userJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:User",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
		],
		"userName": "collisiontest@example.com",
		"active": true,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
			"posixUserName": "collisiontest"
		}
	}`
	user := userFromJson(userJson)
	userFilter := UserFilter(s.mgr)
	err := userFilter.Filter(context.TODO(), user)
	c.Assert(err, check.IsNil)
	err = s.mgr.UserStore.Insert(context.TODO(), user)
	c.Assert(err, check.IsNil)

	// Get the actual assigned posixUserId from the user
	userNav := user.Navigator()
	c.Assert(userNav.Dot(store.UserExtURI).HasError(), check.Equals, false)
	c.Assert(userNav.Dot("posixUserId").HasError(), check.Equals, false)
	userUid := int(userNav.Current().Raw().(int64))
	userNav.Retract()

	// Now try to create a group with the same GID as the user's UID
	groupJson := `{
		"schemas": [
			"urn:ietf:params:scim:schemas:core:2.0:Group",
			"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"
		],
		"displayName": "Conflicting Group",
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"posixGroupName": "conflictgroup",
			"posixGroupId": ` + fmt.Sprintf("%d", userUid) + `
		}
	}`
	group := groupFromJson(groupJson)
	err = s.filter.Filter(context.TODO(), group)

	// This should fail because the GID is already used by a user with the same UID
	c.Assert(err, check.NotNil)
	c.Assert(err.Error(), check.Matches, ".*already taken.*|.*conflicts.*")
}

func (s *GroupFiltersSuite) TestCoerceToPosixName(c *check.C) {
	tests := []struct {
		displayName string
		expected    string
	}{
		{"Simple Group", "simple_group"},
		{"Group With Numbers 123", "group_with_numbers_123"},
		{"Group@#$%Special", "group_special"},
		{"", "group"},
		{"123StartingWithNumber", "group_123startingwithnumber"},
		{"_ValidName", "_validname"},
		{"Very Long Group Name That Exceeds Thirty Two Characters", "very_long_group_name_that_exceed"},
		{"Mixed-Case_Name", "mixed-case_name"},
	}

	for _, test := range tests {
		result := coerceToPosixName(test.displayName)
		c.Assert(result, check.Equals, test.expected, check.Commentf("Input: %s", test.displayName))
	}
}

func (s *GroupFiltersSuite) TestGroupFilterMissingDisplayName(c *check.C) {
	// Test creating a group without a displayName
	groupJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"]
	}`
	group := groupFromJson(groupJson)
	err := s.filter.Filter(context.TODO(), group)
	c.Assert(err, check.NotNil)

	// Check that it's a 400-level client error, not a 500-level server error
	c.Assert(err.Error(), check.Matches, ".*missing required field 'displayName'.*")
	c.Assert(err.Error(), check.Not(check.Matches), ".*internal.*")
}

func (s *GroupFiltersSuite) TestGroupFilterEmptyDisplayName(c *check.C) {
	// Test creating a group without a displayName
	groupJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"displayName": ""
	}`
	group := groupFromJson(groupJson)
	err := s.filter.Filter(context.TODO(), group)
	c.Assert(err, check.NotNil)

	// Check that it's a 400-level client error, not a 500-level server error
	c.Assert(err.Error(), check.Matches, ".*missing required field 'displayName'.*")
	c.Assert(err.Error(), check.Not(check.Matches), ".*internal.*")
}

func groupFromJson(jsonData string) *prop.Resource {
	group := prop.NewResource(store.GroupResourceType())
	err := scimJson.Deserialize([]byte(jsonData), group)
	if err != nil {
		panic(err)
	}
	return group
}
