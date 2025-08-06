/*
 * group_store_test.go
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

package store

// NOTE: This test suite provides comprehensive tests for GroupStore functionality.
// Some tests involving group members are currently skipped due to SQLite parameter
// placeholder compatibility issues that need to be resolved in the implementation.
// Working tests cover: basic CRUD operations, duplicate checking, version conflicts,
// caching, database schema validation, and clear operations.

import (
	"context"
	"database/sql"
	"strconv"
	"testing"

	"github.com/google/uuid"
	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"gopkg.in/check.v1"
)

type GroupStoreSuite struct{}

var _ = check.Suite(&GroupStoreSuite{})

// setupStoreManager creates a new in-memory store manager for testing
func (suite *GroupStoreSuite) setupStoreManager(c *check.C) *StoreManager {
	manager, err := NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	c.Assert(manager, check.NotNil)

	err = manager.InitializeSchema()
	c.Assert(err, check.IsNil)

	return manager
}

func (suite *GroupStoreSuite) TestGroupStoreBasicOperations(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Test initial empty state
	count, err := store.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 0)

	// Test inserting a simple group (no members)
	group := sqlGroup{
		DisplayName: "Test Group",
		GroupID:     2001,
		POSIXName:   "test-group",
		Members:     []GroupMember{},
	}

	resource := group.MustResource()
	err = store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Check that the group was inserted
	count, err = store.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 1)

	// Check that the resource was updated with database values
	c.Assert(resourceValueAt(resource, "id"), check.NotNil)
	c.Assert(resourceValueAt(resource, "meta", "version"), check.NotNil)
	c.Assert(resourceValueAt(resource, "meta", "created"), check.NotNil)
	c.Assert(resourceValueAt(resource, "meta", "lastModified"), check.NotNil)
}

func (suite *GroupStoreSuite) TestGroupStoreGet(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Insert a test group
	group := sqlGroup{
		DisplayName: "Test Get Group",
		GroupID:     2002,
		POSIXName:   "test-get-group",
		Members:     []GroupMember{},
	}

	resource := group.MustResource()
	err := store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Get the inserted group ID
	groupID := resourceValueAt(resource, "id").(string)

	// Test Get operation
	retrieved, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)
	c.Assert(retrieved, check.NotNil)

	// Verify the retrieved group properties
	c.Assert(resourceValueAt(retrieved, "id"), check.Equals, groupID)
	c.Assert(resourceValueAt(retrieved, "displayName"), check.Equals, "Test Get Group")
	c.Assert(resourceValueAt(retrieved, "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group", "posixGroupId"), check.Equals, int64(2002))
	c.Assert(resourceValueAt(retrieved, "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group", "posixGroupName"), check.Equals, "test-get-group")

	// Test Get with non-existent ID
	_, err = store.Get(ctx, "999", nil)
	c.Assert(err, check.ErrorMatches, ".*not found.*")
}

func (suite *GroupStoreSuite) TestGroupStoreWithMembers(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Create test users first
	user1 := sqlUser{
		UserName:    "user1@example.com",
		Email:       "user1@example.com",
		DisplayName: func() *string { s := "User One"; return &s }(),
		Active:      true,
		UserID:      1001,
		Locked:      false,
	}

	user2 := sqlUser{
		UserName:    "user2@example.com",
		Email:       "user2@example.com",
		DisplayName: func() *string { s := "User Two"; return &s }(),
		Active:      true,
		UserID:      1002,
		Locked:      false,
	}

	// Insert users into the store
	userResource1 := user1.MustResource()
	err := manager.UserStore.Insert(ctx, userResource1)
	c.Assert(err, check.IsNil)

	userResource2 := user2.MustResource()
	err = manager.UserStore.Insert(ctx, userResource2)
	c.Assert(err, check.IsNil)

	// Create a group with members
	group := sqlGroup{
		DisplayName: "Group With Members",
		GroupID:     2003,
		POSIXName:   "group-with-members",
		Members: []GroupMember{
			{Value: "1", Display: "User One"},
			{Value: "2", Display: "User Two"},
		},
	}

	resource := group.MustResource()
	err = store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Verify the group was created with members
	groupID := resourceValueAt(resource, "id").(string)
	retrieved, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)

	// Check members in the retrieved resource
	nav := retrieved.Navigator()
	nav.Dot("members")
	c.Assert(nav.HasError(), check.Equals, false)
	c.Assert(nav.Current().IsUnassigned(), check.Equals, false)

	memberCount := 0
	memberValues := make(map[string]bool)
	memberDisplays := make(map[string]string)
	nav.ForEachChild(func(index int, child prop.Property) error {
		memberCount++
		memberMap := child.Raw().(map[string]interface{})
		c.Assert(memberMap["value"], check.NotNil)
		memberValues[memberMap["value"].(string)] = true
		if display, exists := memberMap["display"]; exists {
			memberDisplays[memberMap["value"].(string)] = display.(string)
		}
		return nil
	})
	c.Assert(memberCount, check.Equals, 2)
	c.Assert(memberValues["1"], check.Equals, true)
	c.Assert(memberValues["2"], check.Equals, true)
	// Verify display values are preserved
	c.Assert(memberDisplays["1"], check.Equals, "User One")
	c.Assert(memberDisplays["2"], check.Equals, "User Two")

	// Verify group membership was created in database
	// First get the internal ID from the UUID
	var internalGroupID int64
	err = manager.DB.QueryRow("SELECT id FROM groups WHERE uuid = ?", groupID).Scan(&internalGroupID)
	c.Assert(err, check.IsNil)

	var membershipCount int
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups_licensed_users WHERE group_id = ?", internalGroupID).Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	c.Assert(membershipCount, check.Equals, 2)
}

func (suite *GroupStoreSuite) TestGroupStoreMemberWithNonExistentUser(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Try to create a group with a non-existent user
	group := sqlGroup{
		DisplayName: "Group With Non-Existent Member",
		GroupID:     2004,
		POSIXName:   "group-non-existent-member",
		Members: []GroupMember{
			{Value: "nonexistent@example.com", Display: "Non Existent User"},
		},
	}

	resource := group.MustResource()
	err := store.Insert(ctx, resource)
	c.Assert(err, check.IsNil) // Should succeed but skip the non-existent user

	// Verify the group was created but has no members in the database
	groupID := resourceValueAt(resource, "id").(string)
	// First get the internal ID from the UUID
	var internalGroupID int64
	err = manager.DB.QueryRow("SELECT id FROM groups WHERE uuid = ?", groupID).Scan(&internalGroupID)
	c.Assert(err, check.IsNil)

	var membershipCount int
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups_licensed_users WHERE group_id = ?", internalGroupID).Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	c.Assert(membershipCount, check.Equals, 0)
}

func (suite *GroupStoreSuite) TestGroupStoreDuplicateChecks(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Insert initial group
	group1 := sqlGroup{
		DisplayName: "Original Group",
		GroupID:     2005,
		POSIXName:   "original-group",
		Members:     []GroupMember{},
	}

	resource1 := group1.MustResource()
	err := store.Insert(ctx, resource1)
	c.Assert(err, check.IsNil)

	// Try to insert group with duplicate GroupID
	group2 := sqlGroup{
		DisplayName: "Duplicate GID Group",
		GroupID:     2005, // Same as group1
		POSIXName:   "duplicate-gid-group",
		Members:     []GroupMember{},
	}

	resource2 := group2.MustResource()
	err = store.Insert(ctx, resource2)
	c.Assert(err, check.ErrorMatches, ".*already exists.*")

	// Try to insert group with duplicate POSIXName
	group3 := sqlGroup{
		DisplayName: "Duplicate Name Group",
		GroupID:     2006,
		POSIXName:   "original-group", // Same as group1
		Members:     []GroupMember{},
	}

	resource3 := group3.MustResource()
	err = store.Insert(ctx, resource3)
	c.Assert(err, check.ErrorMatches, ".*already exists.*")

	// Verify only one group exists
	count, err := store.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 1)
}

func (suite *GroupStoreSuite) TestGroupStoreReplace(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Create test users
	user1 := sqlUser{
		UserName:    "user1@example.com",
		Email:       "user1@example.com",
		DisplayName: func() *string { s := "User One"; return &s }(),
		Active:      true,
		UserID:      1001,
		Locked:      false,
	}

	user2 := sqlUser{
		UserName:    "user2@example.com",
		Email:       "user2@example.com",
		DisplayName: func() *string { s := "User Two"; return &s }(),
		Active:      true,
		UserID:      1002,
		Locked:      false,
	}

	user3 := sqlUser{
		UserName:    "user3@example.com",
		Email:       "user3@example.com",
		DisplayName: func() *string { s := "User Three"; return &s }(),
		Active:      true,
		UserID:      1003,
		Locked:      false,
	}

	// Insert users into the store
	userResource1 := user1.MustResource()
	err := manager.UserStore.Insert(ctx, userResource1)
	c.Assert(err, check.IsNil)

	userResource2 := user2.MustResource()
	err = manager.UserStore.Insert(ctx, userResource2)
	c.Assert(err, check.IsNil)

	userResource3 := user3.MustResource()
	err = manager.UserStore.Insert(ctx, userResource3)
	c.Assert(err, check.IsNil)

	// Insert initial group with one member
	original := sqlGroup{
		DisplayName: "Original Group",
		GroupID:     2007,
		POSIXName:   "original-group",
		Members: []GroupMember{
			{Value: "1", Display: "User One"},
		},
	}

	originalResource := original.MustResource()
	err = store.Insert(ctx, originalResource)
	c.Assert(err, check.IsNil)

	// Get the current state for replacement
	groupID := resourceValueAt(originalResource, "id").(string)
	current, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)

	// Create replacement with updated properties and different members
	replacement := sqlGroup{
		DisplayName: "Updated Group",
		GroupID:     2008,            // Changed
		POSIXName:   "updated-group", // Changed
		Members: []GroupMember{
			{Value: "2", Display: "User Two"},
			{Value: "3", Display: "User Three"},
		},
	}

	replacementResource := replacement.MustResource()
	err = store.Replace(ctx, current, replacementResource)
	c.Assert(err, check.IsNil)

	// Verify the replacement
	updated, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)

	// Check updated properties
	c.Assert(resourceValueAt(updated, "displayName"), check.Equals, "Updated Group")
	c.Assert(resourceValueAt(updated, "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group", "posixGroupId"), check.Equals, int64(2008))
	c.Assert(resourceValueAt(updated, "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group", "posixGroupName"), check.Equals, "updated-group")

	// Verify new members
	nav := updated.Navigator()
	nav.Dot("members")
	c.Assert(nav.HasError(), check.Equals, false)
	c.Assert(nav.Current().IsUnassigned(), check.Equals, false)

	memberCount := 0
	memberValues := make(map[string]bool)
	memberDisplays := make(map[string]string)
	nav.ForEachChild(func(index int, child prop.Property) error {
		memberCount++
		memberMap := child.Raw().(map[string]interface{})
		c.Assert(memberMap["value"], check.NotNil)
		memberValues[memberMap["value"].(string)] = true
		if display, exists := memberMap["display"]; exists {
			memberDisplays[memberMap["value"].(string)] = display.(string)
		}
		return nil
	})
	c.Assert(memberCount, check.Equals, 2)
	c.Assert(memberValues["2"], check.Equals, true)
	c.Assert(memberValues["3"], check.Equals, true)
	// Ensure old member is not present
	c.Assert(memberValues["1"], check.Equals, false)
	// Verify display values are preserved for the new members
	c.Assert(memberDisplays["2"], check.Equals, "User Two")
	c.Assert(memberDisplays["3"], check.Equals, "User Three")

	// Verify membership in database - should be 2 new members, not the old one
	// First get the internal ID from the UUID
	var internalGroupID int64
	err = manager.DB.QueryRow("SELECT id FROM groups WHERE uuid = ?", groupID).Scan(&internalGroupID)
	c.Assert(err, check.IsNil)

	var membershipCount int
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups_licensed_users WHERE group_id = ?", internalGroupID).Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	c.Assert(membershipCount, check.Equals, 2)

	// Verify specific memberships exist in database
	var user2InGroup, user3InGroup, user1InGroup int
	err = manager.DB.QueryRow(`
		SELECT COUNT(*) FROM groups_licensed_users glu 
		JOIN licensed_users lu ON glu.user_id = lu.id 
		WHERE glu.group_id = ? AND lu.user_name = ?`, internalGroupID, "user2@example.com").Scan(&user2InGroup)
	c.Assert(err, check.IsNil)
	c.Assert(user2InGroup, check.Equals, 1)

	err = manager.DB.QueryRow(`
		SELECT COUNT(*) FROM groups_licensed_users glu 
		JOIN licensed_users lu ON glu.user_id = lu.id 
		WHERE glu.group_id = ? AND lu.user_name = ?`, internalGroupID, "user3@example.com").Scan(&user3InGroup)
	c.Assert(err, check.IsNil)
	c.Assert(user3InGroup, check.Equals, 1)

	err = manager.DB.QueryRow(`
		SELECT COUNT(*) FROM groups_licensed_users glu 
		JOIN licensed_users lu ON glu.user_id = lu.id 
		WHERE glu.group_id = ? AND lu.user_name = ?`, internalGroupID, "user1@example.com").Scan(&user1InGroup)
	c.Assert(err, check.IsNil)
	c.Assert(user1InGroup, check.Equals, 0) // Should not be in group anymore
}

func (suite *GroupStoreSuite) TestGroupStoreReplaceConflictChecks(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Insert two groups
	group1 := sqlGroup{
		DisplayName: "Group One",
		GroupID:     2009,
		POSIXName:   "group-one",
		Members:     []GroupMember{},
	}

	group2 := sqlGroup{
		DisplayName: "Group Two",
		GroupID:     2010,
		POSIXName:   "group-two",
		Members:     []GroupMember{},
	}

	resource1 := group1.MustResource()
	resource2 := group2.MustResource()

	err := store.Insert(ctx, resource1)
	c.Assert(err, check.IsNil)
	err = store.Insert(ctx, resource2)
	c.Assert(err, check.IsNil)

	// Get current state of group1
	groupID1 := resourceValueAt(resource1, "id").(string)
	current1, err := store.Get(ctx, groupID1, nil)
	c.Assert(err, check.IsNil)

	// Try to replace group1 with properties that conflict with group2
	conflictUpdate := sqlGroup{
		DisplayName: "Updated Group One",
		GroupID:     2010, // Same as group2
		POSIXName:   "updated-group-one",
		Members:     []GroupMember{},
	}

	conflictResource := conflictUpdate.MustResource()
	err = store.Replace(ctx, current1, conflictResource)
	c.Assert(err, check.ErrorMatches, ".*already exists.*")

	// Try POSIXName conflict
	conflictUpdate2 := sqlGroup{
		DisplayName: "Updated Group One",
		GroupID:     2011,
		POSIXName:   "group-two", // Same as group2
		Members:     []GroupMember{},
	}

	conflictResource2 := conflictUpdate2.MustResource()
	err = store.Replace(ctx, current1, conflictResource2)
	c.Assert(err, check.ErrorMatches, ".*already exists.*")
}

func (suite *GroupStoreSuite) TestGroupStoreVersionConflict(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Insert a group
	group := sqlGroup{
		DisplayName: "Version Test Group",
		GroupID:     2012,
		POSIXName:   "version-test-group",
		Members:     []GroupMember{},
	}

	resource := group.MustResource()
	err := store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Get current state
	groupID := resourceValueAt(resource, "id").(string)
	current, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)

	// Modify the version to simulate a conflict
	nav := current.Navigator()
	nav.Dot("meta").Dot("version")
	err = nav.Replace("wrong-version").Error()
	c.Assert(err, check.IsNil)

	// Try to replace with wrong version
	update := sqlGroup{
		DisplayName: "Updated Version Test Group",
		GroupID:     2013,
		POSIXName:   "updated-version-test-group",
		Members:     []GroupMember{},
	}

	updateResource := update.MustResource()
	err = store.Replace(ctx, current, updateResource)
	c.Assert(err, check.ErrorMatches, ".*conflict.*")
}

func (suite *GroupStoreSuite) TestGroupStoreDelete(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Create a test user first
	user1 := sqlUser{
		UserName:    "deleteuser@example.com",
		Email:       "deleteuser@example.com",
		DisplayName: func() *string { s := "Delete User"; return &s }(),
		Active:      true,
		UserID:      1101,
		Locked:      false,
	}

	// Insert user into the store
	userResource1 := user1.MustResource()
	err := manager.UserStore.Insert(ctx, userResource1)
	c.Assert(err, check.IsNil)

	// Create a group with a member
	group := sqlGroup{
		DisplayName: "Delete Test Group",
		GroupID:     4001,
		POSIXName:   "delete-test-group",
		Members: []GroupMember{
			{Value: "1", Display: "Delete User"},
		},
	}

	resource := group.MustResource()
	err = store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Verify the group was created
	groupID := resourceValueAt(resource, "id").(string)
	retrieved, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)
	c.Assert(retrieved, check.NotNil)

	// Verify initial count
	count, err := store.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 1)

	// Verify group membership exists in database
	// First get the internal ID from the UUID
	var internalGroupID int64
	err = manager.DB.QueryRow("SELECT id FROM groups WHERE uuid = ?", groupID).Scan(&internalGroupID)
	c.Assert(err, check.IsNil)

	var membershipCount int
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups_licensed_users WHERE group_id = ?", internalGroupID).Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	c.Assert(membershipCount, check.Equals, 1)

	// Test delete operation
	err = store.Delete(ctx, retrieved)
	c.Assert(err, check.IsNil)

	// Verify the group is gone
	_, err = store.Get(ctx, groupID, nil)
	c.Assert(err, check.ErrorMatches, ".*not found.*")

	// Verify count is now 0
	count, err = store.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 0)

	// Verify group membership was also deleted (cascade)
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups_licensed_users WHERE group_id = ?", internalGroupID).Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	c.Assert(membershipCount, check.Equals, 0)

	// Verify user still exists (should not be affected by group deletion)
	userID := resourceValueAt(userResource1, "id").(string)
	retrievedUser, err := manager.UserStore.Get(ctx, userID, nil)
	c.Assert(err, check.IsNil)
	c.Assert(retrievedUser, check.NotNil)
}

func (suite *GroupStoreSuite) TestGroupStoreQuery(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Create test groups
	group1 := sqlGroup{
		DisplayName: "Query Test Group Alpha",
		GroupID:     3001,
		POSIXName:   "query-alpha",
		Members:     []GroupMember{},
	}

	group2 := sqlGroup{
		DisplayName: "Query Test Group Beta",
		GroupID:     3002,
		POSIXName:   "query-beta",
		Members:     []GroupMember{},
	}

	group3 := sqlGroup{
		DisplayName: "Query Test Group Gamma",
		GroupID:     3003,
		POSIXName:   "query-gamma",
		Members:     []GroupMember{},
	}

	// Insert groups
	resource1 := group1.MustResource()
	err := store.Insert(ctx, resource1)
	c.Assert(err, check.IsNil)

	resource2 := group2.MustResource()
	err = store.Insert(ctx, resource2)
	c.Assert(err, check.IsNil)

	resource3 := group3.MustResource()
	err = store.Insert(ctx, resource3)
	c.Assert(err, check.IsNil)

	// Test 1: Query all groups (no filter)
	resources, err := store.Query(ctx, "", nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(len(resources), check.Equals, 3)

	// Test 2: Query with filter by displayName
	resources, err = store.Query(ctx, `displayName eq "Query Test Group Alpha"`, nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(len(resources), check.Equals, 1)
	c.Assert(resourceValueAt(resources[0], "displayName"), check.Equals, "Query Test Group Alpha")

	// Test 3: Query with filter by posixGroupId
	resources, err = store.Query(ctx, `urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group:posixGroupId eq 3002`, nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(len(resources), check.Equals, 1)
	c.Assert(resourceValueAt(resources[0], "displayName"), check.Equals, "Query Test Group Beta")

	// Test 4: Query with sorting by displayName
	sort := &crud.Sort{By: "displayName", Order: crud.SortAsc}
	resources, err = store.Query(ctx, "", sort, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(len(resources), check.Equals, 3)
	c.Assert(resourceValueAt(resources[0], "displayName"), check.Equals, "Query Test Group Alpha")
	c.Assert(resourceValueAt(resources[1], "displayName"), check.Equals, "Query Test Group Beta")
	c.Assert(resourceValueAt(resources[2], "displayName"), check.Equals, "Query Test Group Gamma")

	// Test 5: Query with pagination
	pagination := &crud.Pagination{StartIndex: 1, Count: 2}
	resources, err = store.Query(ctx, "", nil, pagination, nil)
	c.Assert(err, check.IsNil)
	c.Assert(len(resources), check.Equals, 2)

	// Test 6: Query with filter that matches no groups
	resources, err = store.Query(ctx, `displayName eq "Non-existent Group"`, nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(len(resources), check.Equals, 0)
}

func (suite *GroupStoreSuite) TestGroupStoreIDsAreValidUUIDs(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Insert a test group
	group := sqlGroup{
		DisplayName: "UUID Test Group",
		GroupID:     2010,
		POSIXName:   "uuid-test-group",
		Members:     []GroupMember{},
	}

	resource := group.MustResource()
	err := store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Get the inserted group ID and verify it's a valid UUID
	groupID := resourceValueAt(resource, "id").(string)
	c.Assert(groupID, check.Not(check.Equals), "")

	// Validate that the group ID is a valid UUID (not a number)
	parsedUUID, err := uuid.Parse(groupID)
	c.Assert(err, check.IsNil, check.Commentf("Group ID '%s' should be a valid UUID", groupID))
	c.Assert(parsedUUID.String(), check.Equals, groupID)

	// Test Get operation and verify the returned ID is also a valid UUID
	retrieved, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)
	c.Assert(retrieved, check.NotNil)

	retrievedID := resourceValueAt(retrieved, "id").(string)
	c.Assert(retrievedID, check.Equals, groupID)

	// Validate the retrieved ID is also a valid UUID
	parsedRetrievedUUID, err := uuid.Parse(retrievedID)
	c.Assert(err, check.IsNil, check.Commentf("Retrieved group ID '%s' should be a valid UUID", retrievedID))
	c.Assert(parsedRetrievedUUID.String(), check.Equals, retrievedID)

	// Test Query operation and verify returned IDs are valid UUIDs
	resources, err := store.Query(ctx, `displayName eq "UUID Test Group"`, nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(len(resources), check.Equals, 1)

	queriedID := resourceValueAt(resources[0], "id").(string)
	c.Assert(queriedID, check.Equals, groupID)

	// Validate the queried ID is also a valid UUID
	parsedQueriedUUID, err := uuid.Parse(queriedID)
	c.Assert(err, check.IsNil, check.Commentf("Queried group ID '%s' should be a valid UUID", queriedID))
	c.Assert(parsedQueriedUUID.String(), check.Equals, queriedID)
}

func (suite *GroupStoreSuite) TestGroupStoreDisplayValuePrecedence(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Create a test user with a specific display name
	user := sqlUser{
		UserName:    "testuser@example.com",
		Email:       "testuser@example.com",
		DisplayName: func() *string { s := "Database User Name"; return &s }(),
		Active:      true,
		UserID:      1005,
		Locked:      false,
	}

	// Insert user into the store
	userResource := user.MustResource()
	err := manager.UserStore.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	// Get the user's internal ID for the group membership
	var userInternalID int
	err = manager.DB.QueryRow("SELECT id FROM licensed_users WHERE user_name = ?", "testuser@example.com").Scan(&userInternalID)
	c.Assert(err, check.IsNil)

	// Create a group with a member that has a DIFFERENT display name than what's in the user table
	group := sqlGroup{
		DisplayName: "Display Precedence Test Group",
		GroupID:     2010,
		POSIXName:   "display-precedence-test",
		Members: []GroupMember{
			{Value: strconv.Itoa(userInternalID), Display: "SCIM Provided Display Name"},
		},
	}

	resource := group.MustResource()
	err = store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Verify the group was created
	groupID := resourceValueAt(resource, "id").(string)
	retrieved, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)

	// Check that the SCIM-provided display name is used, NOT the user's database display name
	nav := retrieved.Navigator()
	nav.Dot("members")
	c.Assert(nav.HasError(), check.Equals, false)
	c.Assert(nav.Current().IsUnassigned(), check.Equals, false)

	memberCount := 0
	var retrievedDisplay string
	nav.ForEachChild(func(index int, child prop.Property) error {
		memberCount++
		memberMap := child.Raw().(map[string]interface{})
		c.Assert(memberMap["value"], check.NotNil)
		c.Assert(memberMap["value"].(string), check.Equals, strconv.Itoa(userInternalID))
		if display, exists := memberMap["display"]; exists {
			retrievedDisplay = display.(string)
		}
		return nil
	})
	c.Assert(memberCount, check.Equals, 1)

	// Verify that the SCIM-provided display name takes precedence over the user's display name
	c.Assert(retrievedDisplay, check.Equals, "SCIM Provided Display Name")
	c.Assert(retrievedDisplay, check.Not(check.Equals), "Database User Name") // Should NOT be the database name

	// Also verify in the database that the display field was stored correctly
	var storedDisplay string
	var internalGroupID int64
	err = manager.DB.QueryRow("SELECT id FROM groups WHERE uuid = ?", groupID).Scan(&internalGroupID)
	c.Assert(err, check.IsNil)

	err = manager.DB.QueryRow("SELECT display FROM groups_licensed_users WHERE group_id = ? AND user_id = ?",
		internalGroupID, userInternalID).Scan(&storedDisplay)
	c.Assert(err, check.IsNil)
	c.Assert(storedDisplay, check.Equals, "SCIM Provided Display Name")
}

func (suite *GroupStoreSuite) TestGroupStoreDisplayValueFallback(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Create a test user with a display name
	user := sqlUser{
		UserName:    "fallbackuser@example.com",
		Email:       "fallbackuser@example.com",
		DisplayName: func() *string { s := "User Display Name From DB"; return &s }(),
		Active:      true,
		UserID:      1006,
		Locked:      false,
	}

	// Insert user into the store
	userResource := user.MustResource()
	err := manager.UserStore.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	// Get the user's internal ID for the group membership
	var userInternalID int
	err = manager.DB.QueryRow("SELECT id FROM licensed_users WHERE user_name = ?", "fallbackuser@example.com").Scan(&userInternalID)
	c.Assert(err, check.IsNil)

	// Create a group with a member that has NO display name (empty string)
	group := sqlGroup{
		DisplayName: "Display Fallback Test Group",
		GroupID:     2011,
		POSIXName:   "display-fallback-test",
		Members: []GroupMember{
			{Value: strconv.Itoa(userInternalID), Display: ""}, // Empty display name
		},
	}

	resource := group.MustResource()
	err = store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Verify the group was created
	groupID := resourceValueAt(resource, "id").(string)
	retrieved, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)

	// Check that the user's database display name is used as fallback
	nav := retrieved.Navigator()
	nav.Dot("members")
	c.Assert(nav.HasError(), check.Equals, false)
	c.Assert(nav.Current().IsUnassigned(), check.Equals, false)

	memberCount := 0
	var retrievedDisplay string
	nav.ForEachChild(func(index int, child prop.Property) error {
		memberCount++
		memberMap := child.Raw().(map[string]interface{})
		c.Assert(memberMap["value"], check.NotNil)
		c.Assert(memberMap["value"].(string), check.Equals, strconv.Itoa(userInternalID))
		if display, exists := memberMap["display"]; exists {
			retrievedDisplay = display.(string)
		}
		return nil
	})
	c.Assert(memberCount, check.Equals, 1)

	// Verify that the user's display name from the database is used as fallback
	c.Assert(retrievedDisplay, check.Equals, "User Display Name From DB")

	// Verify in the database that NULL was stored (not an empty string)
	var storedDisplay sql.NullString
	var internalGroupID int64
	err = manager.DB.QueryRow("SELECT id FROM groups WHERE uuid = ?", groupID).Scan(&internalGroupID)
	c.Assert(err, check.IsNil)

	err = manager.DB.QueryRow("SELECT display FROM groups_licensed_users WHERE group_id = ? AND user_id = ?",
		internalGroupID, userInternalID).Scan(&storedDisplay)
	c.Assert(err, check.IsNil)
	c.Assert(storedDisplay.String, check.Equals, "")   // NULL values scan as empty string
	c.Assert(storedDisplay.Valid, check.Equals, false) // Should be NULL (invalid)
}

// TestGroupStoreDuplicateMembers verifies that duplicate group members are properly handled
func (suite *GroupStoreSuite) TestGroupStoreDuplicateMembers(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Create a test user first
	user := sqlUser{
		UserName:    "duplicateuser@example.com",
		Email:       "duplicateuser@example.com",
		DisplayName: func() *string { s := "Duplicate User"; return &s }(),
		Active:      true,
		UserID:      5001,
		Locked:      false,
	}

	// Insert user into the store
	userResource := user.MustResource()
	err := manager.UserStore.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	// Get the user's ID
	userID := resourceValueAt(userResource, "id").(string)

	// Create a group with duplicate members (same user twice)
	group := sqlGroup{
		DisplayName: "Duplicate Member Test",
		GroupID:     5100,
		POSIXName:   "duplicate-member-test",
		Members: []GroupMember{
			{Value: userID, Display: "Duplicate User"},
			{Value: userID, Display: "Duplicate User"}, // Same user repeated
		},
	}

	resource := group.MustResource()
	err = store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Verify the group was created
	groupID := resourceValueAt(resource, "id").(string)
	
	// First get the internal ID from the UUID
	var internalGroupID int64
	err = manager.DB.QueryRow("SELECT id FROM groups WHERE uuid = ?", groupID).Scan(&internalGroupID)
	c.Assert(err, check.IsNil)

	// In the current implementation, duplicates are deduplicated, so we should see only one entry
	var membershipCount int
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups_licensed_users WHERE group_id = ?", internalGroupID).Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	
	// Even though we specified the user twice, there should only be one membership in the database
	// due to deduplication in the code and SQL unique constraints
	c.Assert(membershipCount, check.Equals, 1)

	// Retrieve the group to check the returned representation
	retrieved, err := store.Get(ctx, groupID, nil)
	c.Assert(err, check.IsNil)

	// Check members in the retrieved resource
	nav := retrieved.Navigator()
	nav.Dot("members")
	c.Assert(nav.HasError(), check.Equals, false)
	c.Assert(nav.Current().IsUnassigned(), check.Equals, false)

	memberCount := 0
	memberValues := make(map[string]bool)
	nav.ForEachChild(func(index int, child prop.Property) error {
		memberCount++
		memberMap := child.Raw().(map[string]interface{})
		c.Assert(memberMap["value"], check.NotNil)
		memberValues[memberMap["value"].(string)] = true
		return nil
	})
	
	// The retrieved members should reflect what's in the database (deduplicated)
	c.Assert(memberCount, check.Equals, 1)
	c.Assert(memberValues[userID], check.Equals, true)
}

// TestGroupStoreDatabaseConstraints tests that database constraint errors when adding
// duplicate members are properly handled
func (suite *GroupStoreSuite) TestGroupStoreDatabaseConstraints(c *check.C) {
	manager := suite.setupStoreManager(c)
	defer manager.Close()

	ctx := context.TODO()
	store := manager.GroupStore

	// Create a test user first
	user := sqlUser{
		UserName:    "constraintuser@example.com",
		Email:       "constraintuser@example.com",
		DisplayName: func() *string { s := "Constraint Test User"; return &s }(),
		Active:      true,
		UserID:      5002,
		Locked:      false,
	}

	// Insert user into the store
	userResource := user.MustResource()
	err := manager.UserStore.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	// Get the user's ID
	userID := resourceValueAt(userResource, "id").(string)

	// Create a group with the user as a member
	group := sqlGroup{
		DisplayName: "Constraint Test Group",
		GroupID:     5200,
		POSIXName:   "constraint-test-group",
		Members: []GroupMember{
			{Value: userID, Display: "Constraint Test User"},
		},
	}

	// Insert the group
	resource := group.MustResource()
	err = store.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Get the internal database ID of the group
	groupID := resourceValueAt(resource, "id").(string)
	var internalGroupID int64
	err = manager.DB.QueryRow("SELECT id FROM groups WHERE uuid = ?", groupID).Scan(&internalGroupID)
	c.Assert(err, check.IsNil)

	// Verify there is one member in the group
	var membershipCount int
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups_licensed_users WHERE group_id = ?", internalGroupID).Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	c.Assert(membershipCount, check.Equals, 1)

	// Create a new slice of members with the same user (to bypass the map check in our code)
	// This simulates what would happen if there was a race condition or if the map check somehow failed
	sameMembers := []GroupMember{
		{Value: userID, Display: "Constraint Test User"},
	}

	// Call addGroupMembers directly with a transaction to test the SQL constraint handling
	// This bypasses the map-based deduplication to test the database constraint error path
	tx, err := manager.DB.Begin()
	c.Assert(err, check.IsNil)
	defer tx.Rollback()

	// Add the same member again - this should be caught by the database constraint
	err = store.addGroupMembers(ctx, tx, int(internalGroupID), sameMembers, "constraint-test-group")
	c.Assert(err, check.IsNil) // Should succeed but skip the duplicate due to constraint

	// Verify that the member count is still 1 (no duplicates were added)
	err = tx.QueryRow("SELECT COUNT(*) FROM groups_licensed_users WHERE group_id = ?", internalGroupID).Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	c.Assert(membershipCount, check.Equals, 1)

	// Commit the transaction
	err = tx.Commit()
	c.Assert(err, check.IsNil)
}

func TestGroupStore(t *testing.T) {
	check.TestingT(t)
}
