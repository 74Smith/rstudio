/*
 * store_manager_test.go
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

import (
	"context"
	"testing"

	"gopkg.in/check.v1"
)

type StoreManagerSuite struct{}

var _ = check.Suite(&StoreManagerSuite{})

func TestStoreManager(t *testing.T) {
	check.TestingT(t)
}

func (suite *StoreManagerSuite) TestNewInMemoryStoreManager(c *check.C) {
	// Test creating a new in-memory store manager
	manager, err := NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	c.Assert(manager, check.NotNil)

	// Verify the manager has the expected properties
	c.Assert(manager.DB, check.NotNil)
	c.Assert(manager.Provider, check.Equals, "sqlite") // SQLite in-memory uses "sqlite" provider
	c.Assert(manager.Username, check.Equals, "")
	c.Assert(manager.UserStore, check.NotNil)
	c.Assert(manager.GroupStore, check.NotNil)

	// Test that the database connection is working
	err = manager.DB.Ping()
	c.Assert(err, check.IsNil)

	// Clean up
	defer manager.Close()
}

func (suite *StoreManagerSuite) TestStoreManagerInitializeSchema(c *check.C) {
	manager, err := NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	defer manager.Close()

	// Initialize the schema
	err = manager.InitializeSchema()
	c.Assert(err, check.IsNil)

	// Check what tables actually exist
	rows, err := manager.DB.Query("SELECT name FROM sqlite_master WHERE type='table' ORDER BY name")
	c.Assert(err, check.IsNil)
	defer rows.Close()

	var actualTables []string
	for rows.Next() {
		var tableName string
		err := rows.Scan(&tableName)
		c.Assert(err, check.IsNil)
		actualTables = append(actualTables, tableName)
	}

	// Verify key expected tables exist
	expectedTables := []string{
		"licensed_users",
		"groups",
		"groups_licensed_users",
	}

	for _, tableName := range expectedTables {
		found := false
		for _, actualTable := range actualTables {
			if actualTable == tableName {
				found = true
				break
			}
		}
		c.Assert(found, check.Equals, true, check.Commentf("Table %s should exist", tableName))
	}
}

func (suite *StoreManagerSuite) TestStoreManagerUserOperations(c *check.C) {
	manager, err := NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	defer manager.Close()

	// Initialize the schema
	err = manager.InitializeSchema()
	c.Assert(err, check.IsNil)

	ctx := context.TODO()

	// Test inserting a user through the user store
	sampleUser := sqlUser{
		UserName:    "test.user@example.com",
		Email:       "test.user@example.com",
		DisplayName: func() *string { s := "Test User"; return &s }(),
		Active:      true,
		UserID:      1001,
		Locked:      false,
	}

	resource := sampleUser.MustResource()
	err = manager.UserStore.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Verify the user was inserted
	count, err := manager.UserStore.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 1)

	// Test querying for the user
	users, err := manager.UserStore.Query(ctx, "", nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(users, check.HasLen, 1)

	// Verify user properties
	user := users[0]
	c.Assert(resourceValueAt(user, "userName").(string), check.Equals, sampleUser.UserName)
	c.Assert(user.Navigator().Dot("emails").At(0).Dot("value").Current().Raw().(string), check.Equals, sampleUser.Email)
	c.Assert(resourceValueAt(user, "active").(bool), check.Equals, true)
	c.Assert(resourceValueAt(user, "displayName").(string), check.Equals, "Test User")
}

func (suite *StoreManagerSuite) TestStoreManagerBasicGroupOperations(c *check.C) {
	manager, err := NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	defer manager.Close()

	// Initialize the schema
	err = manager.InitializeSchema()
	c.Assert(err, check.IsNil)

	// Verify that the group store is properly initialized
	c.Assert(manager.GroupStore, check.NotNil)
	c.Assert(manager.GroupStore.db, check.Equals, manager.DB)

	// Verify that we can access the groups table directly
	var groupCount int
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups").Scan(&groupCount)
	c.Assert(err, check.IsNil)
	c.Assert(groupCount, check.Equals, 0)

	// Verify that we can access the groups_licensed_users table directly
	var membershipCount int
	err = manager.DB.QueryRow("SELECT COUNT(*) FROM groups_licensed_users").Scan(&membershipCount)
	c.Assert(err, check.IsNil)
	c.Assert(membershipCount, check.Equals, 0)

	// Test group insertion with the in-memory store manager
	ctx := context.TODO()

	// Create a simple group with no members first
	simpleGroup := sqlGroup{
		DisplayName: "Test Group",
		GroupID:     2001,
		POSIXName:   "test-group",
		Members:     []GroupMember{}, // No members initially
	}

	// Insert the group
	resource := simpleGroup.MustResource()
	err = manager.GroupStore.Insert(ctx, resource)
	c.Assert(err, check.IsNil)

	// Verify group was inserted
	count, err := manager.GroupStore.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 1)

	// Test group with members (requires users to exist first)
	testUser := sqlUser{
		UserName:    "testuser@example.com",
		Email:       "testuser@example.com",
		DisplayName: func() *string { s := "Test User"; return &s }(),
		Active:      true,
		UserID:      1001,
		Locked:      false,
	}

	userResource := testUser.MustResource()
	err = manager.UserStore.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	// Create a group with members
	groupWithMembers := sqlGroup{
		DisplayName: "Group With Members",
		GroupID:     2002,
		POSIXName:   "group-with-members",
		Members: []GroupMember{
			{
				Value:   "1",
				Display: "Test User",
			},
		},
	}

	memberResource := groupWithMembers.MustResource()
	err = manager.GroupStore.Insert(ctx, memberResource)
	c.Assert(err, check.IsNil)

	// Verify total group count
	count, err = manager.GroupStore.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 2)
}

func (suite *StoreManagerSuite) TestStoreManagerMultipleOperations(c *check.C) {
	manager, err := NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)
	defer manager.Close()

	// Initialize the schema
	err = manager.InitializeSchema()
	c.Assert(err, check.IsNil)

	ctx := context.TODO()

	// Insert multiple users
	for i := 0; i < 3; i++ {
		user := sqlUser{
			UserName:    "user" + string(rune('0'+i)) + "@example.com",
			Email:       "user" + string(rune('0'+i)) + "@example.com",
			DisplayName: func() *string { s := "User " + string(rune('0'+i)); return &s }(),
			Active:      true,
			UserID:      int64(1001 + i),
			Locked:      false,
		}

		resource := user.MustResource()
		err = manager.UserStore.Insert(ctx, resource)
		c.Assert(err, check.IsNil)
	}

	// Insert multiple groups (simple groups without members)
	for i := 0; i < 2; i++ {
		group := sqlGroup{
			DisplayName: "Group " + string(rune('A'+i)),
			GroupID:     int64(2001 + i),
			POSIXName:   "group-" + string(rune('a'+i)),
			Members:     []GroupMember{}, // No members
		}

		resource := group.MustResource()
		err = manager.GroupStore.Insert(ctx, resource)
		c.Assert(err, check.IsNil)
	}

	// Verify counts
	userCount, err := manager.UserStore.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(userCount, check.Equals, 3)

	groupCount, err := manager.GroupStore.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(groupCount, check.Equals, 2)

	// Test clearing stores
	err = manager.UserStore.Clear(ctx)
	c.Assert(err, check.IsNil)

	userCount, err = manager.UserStore.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(userCount, check.Equals, 0)
}

func (suite *StoreManagerSuite) TestStoreManagerClose(c *check.C) {
	manager, err := NewInMemoryStoreManager()
	c.Assert(err, check.IsNil)

	// Initialize the schema
	err = manager.InitializeSchema()
	c.Assert(err, check.IsNil)

	// Test that the database is accessible before closing
	err = manager.DB.Ping()
	c.Assert(err, check.IsNil)

	// Close the manager
	err = manager.Close()
	c.Assert(err, check.IsNil)

	// Test that the database is no longer accessible after closing
	err = manager.DB.Ping()
	c.Assert(err, check.NotNil) // Should be some error indicating closed connection
}
