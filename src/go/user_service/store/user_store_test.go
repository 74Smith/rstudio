/*
 * user_store_test.go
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
	"fmt"
	"os"
	"testing"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/rstudio/rstudio-pro/src/go/common"
	"gopkg.in/check.v1"
)

var (
	sampleDisplayName = "Test User"
	userId            = int64(1000)
	groupId           = int64(2000)
)

func getSampleUser() (sampleUser sqlUser) {
	sampleUser = sqlUser{
		UserName:    "test.user@okta.local",
		Email:       "test.user@okta.local",
		DisplayName: &sampleDisplayName,
		Active:      true,
		UserID:      userId,
		Locked:      false,
	}
	userId++
	return
}

func getSampleGroup() (sampleGroup sqlGroup) {
	sampleGroup = sqlGroup{
		DisplayName: fmt.Sprintf("Test Group %d", groupId),
		GroupID:     groupId,
		POSIXName:   fmt.Sprintf("testgroup%d", groupId),
	}
	groupId++
	return
}

type UserStoreSuite struct {
	Manager *StoreManager
	DB      *UserStore
}

func (suite *UserStoreSuite) SetUpTest(c *check.C) {
	// Reset the user ID counter.
	userId = int64(1000)
	if err := suite.Manager.DB.Ping(); err != nil {
		c.Skip(fmt.Sprintf("unreachable database: %v", err))
	}
	// Prepopulate the database with 50 users before each test or benchmark.
	for i := 0; i < 50; i++ {
		sampleUser := getSampleUser()
		c.Assert(suite.DB.Insert(context.TODO(),
			sampleUser.MustResource()), check.IsNil)
	}
}

func (suite *UserStoreSuite) TearDownTest(c *check.C) {
	c.Assert(suite.DB.Clear(context.TODO()), check.IsNil)
}

func (suite *UserStoreSuite) TestClear(c *check.C) {
	count, err := suite.DB.Count(context.TODO(), "")
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 50)
	c.Check(suite.DB.Clear(context.TODO()), check.IsNil)
	count, err = suite.DB.Count(context.TODO(), "")
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 0)
}

func (suite *UserStoreSuite) TestInsertion(c *check.C) {
	sampleUser := getSampleUser()
	resource := sampleUser.MustResource()
	c.Assert(suite.DB.Insert(context.TODO(), resource), check.IsNil)
	c.Check(resourceValueAt(resource, "active").(bool), check.Equals, true)
	c.Check(resourceValueAt(resource, "userName").(string), check.Equals,
		sampleUser.UserName)
	// Check that the triggers generate meta values automatically.
	c.Check(resourceValueAt(resource, "meta", "version").(string),
		check.Not(check.HasLen), 0)
	c.Check(resourceValueAt(resource, "meta", "created").(string),
		check.Not(check.HasLen), 0)
	c.Check(resourceValueAt(resource, "meta", "lastModified").(string),
		check.Not(check.HasLen), 0)
	id := resourceValueAt(resource, "id").(string)
	c.Check(id, check.Not(check.HasLen), 0)
	count, err := suite.DB.Count(context.TODO(),
		fmt.Sprintf("id eq \"%s\"", id))
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 1)
}

func (suite *UserStoreSuite) TestInsertMigration(c *check.C) {
	// This mimics what a local user would look like in the database,
	// with a UserName that matches the PosixName.
	user := sqlUser{
		UserName:  "test.user",
		Active:    true,
		UserID:    userId,
		POSIXName: "test.user",
	}
	resource := user.MustResource()
	c.Assert(suite.DB.Insert(context.TODO(), resource), check.IsNil)

	migrationUser := sqlUser{
		UserName:  "test.user@okta.com",
		Active:    true,
		UserID:    userId,
		POSIXName: "test.user",
	}

	migrationResource := migrationUser.MustResource()
	c.Assert(suite.DB.Insert(context.TODO(), migrationResource), check.IsNil)
}

func (suite *UserStoreSuite) BenchmarkInsertion(c *check.C) {
	c.StopTimer()
	ctx := context.TODO()
	sampleUser := getSampleUser()
	resource := sampleUser.MustResource()
	for i := 0; i < c.N; i++ {
		c.StartTimer()
		c.Assert(suite.DB.Insert(ctx, resource), check.IsNil)
		c.StopTimer()
	}
}

func (suite *UserStoreSuite) TestReplacement(c *check.C) {
	sampleUser := getSampleUser()
	original := sampleUser.MustResource()
	c.Assert(suite.DB.Insert(context.TODO(), original), check.IsNil)
	replacement := original.Clone()
	c.Assert(replaceValueAt(replacement, false, "active"), check.IsNil)
	c.Assert(suite.DB.Replace(context.TODO(), original, replacement),
		check.IsNil)
	c.Check(resourceValueAt(original, "active").(bool), check.Equals, true)
	c.Check(resourceValueAt(replacement, "active").(bool), check.Equals, false)
	c.Check(original.Hash(), check.Not(check.Equals), replacement.Hash())
	// Check that the triggers update meta values automatically.
	c.Check(resourceValueAt(original, "meta", "version").(string),
		check.Not(check.Equals),
		resourceValueAt(replacement, "meta", "version").(string))
	// Check that the creation timestamp has not changed.
	c.Check(resourceValueAt(original, "meta", "created").(string),
		check.Equals,
		resourceValueAt(replacement, "meta", "created").(string))
}

func (suite *UserStoreSuite) BenchmarkReplacement(c *check.C) {
	c.StopTimer()
	ctx := context.TODO()
	sampleUser := getSampleUser()
	resource := sampleUser.MustResource()
	c.Assert(suite.DB.Insert(ctx, resource), check.IsNil)
	for i := 0; i < c.N; i++ {
		// Flip the value of active.
		next := resource.Clone()
		active := resourceValueAt(next, "active").(bool)
		c.Assert(replaceValueAt(next, !active, "active"), check.IsNil)
		c.StartTimer()
		c.Assert(suite.DB.Replace(ctx, resource, next), check.IsNil)
		c.StopTimer()
		resource = next
	}
}

func (suite *UserStoreSuite) TestReplacementDuplicateUserId(c *check.C) {
	user1 := sqlUser{
		UserName:  "test.user@okta.local",
		POSIXName: "test.user",
		Active:    true,
		UserID:    20000,
	}
	resource1 := user1.MustResource()
	c.Assert(suite.DB.Insert(context.TODO(), resource1), check.IsNil)

	user2 := sqlUser{
		UserName:  "test.user2@okta.local",
		POSIXName: "test.user2",
		Active:    true,
		UserID:    20001,
	}

	resource2 := user2.MustResource()
	c.Assert(suite.DB.Insert(context.TODO(), resource2), check.IsNil)

	user2Replacement := sqlUser{
		UserName:  "test.user2@okta.local",
		POSIXName: "test.user2",
		Active:    true,
		UserID:    20000,
	}

	resource2Replacement := user2Replacement.MustResource()
	c.Assert(suite.DB.Replace(context.TODO(), resource2, resource2Replacement), check.NotNil)

	user2Replacement = sqlUser{
		UserName:  "test.user2@okta.local",
		POSIXName: "test.user2",
		Active:    true,
		UserID:    20002,
	}

	resource2Replacement = user2Replacement.MustResource()
	c.Assert(suite.DB.Replace(context.TODO(), resource2, resource2Replacement), check.IsNil)
}

func (suite *UserStoreSuite) TestDeletion(c *check.C) {
	// user is not locked so deletion should fail
	sampleUser := getSampleUser()
	resource := sampleUser.MustResource()
	c.Assert(suite.DB.Insert(context.TODO(), resource), check.IsNil)
	id := resourceValueAt(resource, "id").(string)
	count, err := suite.DB.Count(context.TODO(),
		fmt.Sprintf("id eq \"%s\"", id))
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 1)
	err = suite.DB.Delete(context.TODO(), resource)
	c.Assert(err, check.NotNil, check.Commentf("Deletion should fail for unlocked users"))
	c.Assert(err.Error(), check.Matches, ".*invalidValue: user test.user@okta.local is not locked.*")
	count, err = suite.DB.Count(context.TODO(),
		fmt.Sprintf("id eq \"%s\"", id))
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 1)
}

func (suite *UserStoreSuite) TestLockedDeletion(c *check.C) {
	// user is locked so deletion should succeed
	sampleUser := getSampleUser()
	sampleUser.Locked = true
	c.Assert(suite.DB.Insert(context.TODO(), sampleUser.MustResource()), check.IsNil)
	resource := sampleUser.MustResource()
	c.Assert(suite.DB.Insert(context.TODO(), resource), check.IsNil)
	id := resourceValueAt(resource, "id").(string)
	count, err := suite.DB.Count(context.TODO(),
		fmt.Sprintf("id eq \"%s\"", id))
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 1)
	c.Check(suite.DB.Delete(context.TODO(), resource), check.IsNil)
	count, err = suite.DB.Count(context.TODO(),
		fmt.Sprintf("id eq \"%s\"", id))
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 0)
}

func (suite *UserStoreSuite) TestBasicQuerying(c *check.C) {
	resources, err := suite.DB.Query(context.TODO(), "", nil, nil, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 50)
	resources, err = suite.DB.Query(context.TODO(), "id ne \"invalid\"", nil,
		nil, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 50)
}

func (suite *UserStoreSuite) BenchmarkQueryAll(c *check.C) {
	ctx := context.TODO()
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "", nil, nil, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 50)
	}
}

func (suite *UserStoreSuite) BenchmarkQueryFilter(c *check.C) {
	ctx := context.TODO()
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "id ne \"invalid\"", nil,
			nil, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 50)
	}
}

func (suite *UserStoreSuite) TestQuerySorting(c *check.C) {
	sort := &crud.Sort{By: "id", Order: crud.SortAsc}
	resources, err := suite.DB.Query(context.TODO(), "", sort, nil, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 50)
	first := resources[0]
	sort = &crud.Sort{By: "id", Order: crud.SortDesc}
	resources, err = suite.DB.Query(context.TODO(), "", sort, nil, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 50)
	c.Check(resourceValueAt(first, "id").(string), check.Not(check.Equals),
		resourceValueAt(resources[0], "id").(string))
}

func (suite *UserStoreSuite) BenchmarkSorting(c *check.C) {
	ctx := context.TODO()
	sort := &crud.Sort{By: "id", Order: crud.SortDesc}
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "", sort, nil, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 50)
	}
}

func (suite *UserStoreSuite) TestQueryPagination(c *check.C) {
	pgn := &crud.Pagination{StartIndex: 1, Count: 5}
	resources, err := suite.DB.Query(context.TODO(), "", nil, pgn, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 5)
	first := resources[0]
	pgn = &crud.Pagination{StartIndex: 3, Count: 5}
	resources, err = suite.DB.Query(context.TODO(), "", nil, pgn, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 5)
	c.Check(resourceValueAt(first, "id").(string), check.Not(check.Equals),
		resourceValueAt(resources[0], "id").(string))
}

func (suite *UserStoreSuite) TestQueryPaginationWithFilters(c *check.C) {
	pgn := &crud.Pagination{StartIndex: 1, Count: 5}
	filter := "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserId gt 1025"
	resources, err := suite.DB.Query(context.TODO(), filter, nil, pgn, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 5)
	c.Check(resourceValueAt(resources[0], "id"), check.Equals, "27")

	// Tests that the pagination is applied after the filter.
	pgn = &crud.Pagination{StartIndex: 1, Count: 25}
	filter = "id eq \"50\""
	resources, err = suite.DB.Query(context.TODO(), filter, nil, pgn, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 1)
	c.Check(resourceValueAt(resources[0], "id"), check.Equals, "50")
}

func (suite *UserStoreSuite) BenchmarkLimitFive(c *check.C) {
	ctx := context.TODO()
	pgn := &crud.Pagination{Count: 5}
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "", nil, pgn, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 5)
	}
}

func (suite *UserStoreSuite) BenchmarkPagination(c *check.C) {
	ctx := context.TODO()
	pgn := &crud.Pagination{StartIndex: 1, Count: 49}
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "", nil, pgn, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 49)
	}
}

func (suite *UserStoreSuite) TestResourceCacheQuery(c *check.C) {
	ctx := context.TODO()
	resources, ok := suite.DB.queryResourceCache.GetResources("test")
	c.Assert(ok, check.Equals, false)
	c.Assert(resources, check.IsNil)

	resources, err := suite.DB.Query(ctx, "", nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(resources, check.HasLen, 50)
	cacheKey := getQueryCacheKey("", nil, nil)
	cacheResources, ok := suite.DB.queryResourceCache.GetResources(cacheKey)
	c.Assert(ok, check.Equals, true)
	checkResourceArrayEquality(c, resources, cacheResources)
}

func (suite *UserStoreSuite) TestResourceCacheQueryWithFilter(c *check.C) {
	ctx := context.TODO()
	expectedPosixUserId := 1001
	posixNameFilter := fmt.Sprintf("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserId eq %d", expectedPosixUserId)
	resources, err := suite.DB.Query(ctx, posixNameFilter, nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(resources, check.HasLen, 1)
	cacheKey := getQueryCacheKey(posixNameFilter, nil, nil)
	cacheResources, ok := suite.DB.queryResourceCache.GetResources(cacheKey)
	c.Assert(ok, check.Equals, true)
	checkResourceArrayEquality(c, resources, cacheResources)
}

func (suite *UserStoreSuite) TestResourceCacheQueryWithSort(c *check.C) {
	ctx := context.TODO()
	sort := &crud.Sort{By: "id", Order: crud.SortDesc}
	resources, err := suite.DB.Query(ctx, "", sort, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(resources, check.HasLen, 50)
	cacheKey := getQueryCacheKey("", nil, sort)
	cacheResources, ok := suite.DB.queryResourceCache.GetResources(cacheKey)
	c.Assert(ok, check.Equals, true)
	checkResourceArrayEquality(c, resources, cacheResources)
}

func (suite *UserStoreSuite) TestResourceCacheQueryWithPagination(c *check.C) {
	ctx := context.TODO()
	pgn := &crud.Pagination{StartIndex: 1, Count: 25}
	resources, err := suite.DB.Query(ctx, "", nil, pgn, nil)
	c.Assert(err, check.IsNil)
	c.Assert(resources, check.HasLen, 25)
	cacheKey := getQueryCacheKey("", pgn, nil)
	cacheResources, ok := suite.DB.queryResourceCache.GetResources(cacheKey)
	c.Assert(ok, check.Equals, true)
	checkResourceArrayEquality(c, resources, cacheResources)
}

func (suite *UserStoreSuite) TestResourceCacheBaseQueryWithFilterSortAndPagination(c *check.C) {
	ctx := context.TODO()
	filter := "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserId gt 1025"
	pgn := &crud.Pagination{StartIndex: 1, Count: 10}
	sort := &crud.Sort{By: "id", Order: crud.SortDesc}
	resources, err := suite.DB.Query(ctx, filter, sort, pgn, nil)
	c.Assert(err, check.IsNil)
	c.Assert(resources, check.HasLen, 10)
	cacheKey := getQueryCacheKey(filter, pgn, sort)
	cacheResources, ok := suite.DB.queryResourceCache.GetResources(cacheKey)
	c.Assert(ok, check.Equals, true)
	checkResourceArrayEquality(c, resources, cacheResources)
}

func (suite *UserStoreSuite) TestResourceCacheClearOnInsert(c *check.C) {
	ctx := context.TODO()
	// Query for resources and check that the cache is populated.
	resources, err := suite.DB.Query(ctx, "", nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(resources, check.HasLen, 50)
	cacheKey := getQueryCacheKey("", nil, nil)
	cacheResources, ok := suite.DB.queryResourceCache.GetResources(cacheKey)
	c.Assert(ok, check.Equals, true)
	checkResourceArrayEquality(c, resources, cacheResources)

	count, err := suite.DB.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 50)
	cacheCount, ok := suite.DB.queryResourceCache.GetCount("")
	c.Assert(ok, check.Equals, true)
	c.Assert(count, check.Equals, cacheCount)

	// Insert a new resource and check that the cache is cleared.
	sampleUser := getSampleUser()
	resource := sampleUser.MustResource()
	c.Assert(suite.DB.Insert(ctx, resource), check.IsNil)
	c.Assert(len(suite.DB.queryResourceCache.cache), check.Equals, 0)
	c.Assert(len(suite.DB.queryResourceCache.countCache), check.Equals, 0)
}

func (suite *UserStoreSuite) TestResourceCacheClearOnReplace(c *check.C) {
	ctx := context.TODO()
	// Query for resources and check that the cache is populated.
	resources, err := suite.DB.Query(ctx, "", nil, nil, nil)
	c.Assert(err, check.IsNil)
	c.Assert(resources, check.HasLen, 50)
	cacheKey := getQueryCacheKey("", nil, nil)
	cacheResources, ok := suite.DB.queryResourceCache.GetResources(cacheKey)
	c.Assert(ok, check.Equals, true)
	checkResourceArrayEquality(c, resources, cacheResources)

	count, err := suite.DB.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 50)
	cacheCount, ok := suite.DB.queryResourceCache.GetCount("")
	c.Assert(ok, check.Equals, true)
	c.Assert(count, check.Equals, cacheCount)

	// Replace a resource and check that the cache is cleared.
	sampleUser := getSampleUser()
	resource := sampleUser.MustResource()
	c.Assert(suite.DB.Replace(ctx, resources[0], resource), check.IsNil)
	c.Assert(len(suite.DB.queryResourceCache.cache), check.Equals, 0)
	c.Assert(len(suite.DB.queryResourceCache.countCache), check.Equals, 0)
}

func (suite *UserStoreSuite) TestResourceCacheCount(c *check.C) {
	ctx := context.TODO()
	fmt.Println("TestResourceCacheCount")
	count, err := suite.DB.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 50)

	cacheCount, ok := suite.DB.queryResourceCache.GetCount("")
	c.Assert(ok, check.Equals, true)
	c.Assert(count, check.Equals, cacheCount)
}

func (suite *UserStoreSuite) TestResourceCacheCountWithFilter(c *check.C) {
	ctx := context.TODO()
	filter := "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserId gt 1025"
	count, err := suite.DB.Count(ctx, filter)
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 24)

	cacheCount, ok := suite.DB.queryResourceCache.GetCount(filter)
	c.Assert(ok, check.Equals, true)
	c.Assert(cacheCount, check.Equals, count)
}

// TestUserGroupMembership tests that users correctly include group membership information
func (suite *UserStoreSuite) TestUserGroupMembership(c *check.C) {
	ctx := context.TODO()

	// Create a test user
	user := getSampleUser()
	user.UserName = "groupuser@example.com"
	user.Email = "groupuser@example.com"

	userResource, err := user.Resource()
	c.Assert(err, check.IsNil)

	err = suite.DB.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	userId := resourceValueAt(userResource, "id").(string)

	// Initially, user should have no groups
	retrievedUser, err := suite.DB.Get(ctx, userId, nil)
	c.Assert(err, check.IsNil)

	groups := resourceValueAt(retrievedUser, "groups")
	c.Check(groups, check.IsNil) // No groups initially

	// Create two test groups using the group store
	group1 := getSampleGroup()
	group1.DisplayName = "Test Group 1"
	group1Resource, err := group1.Resource()
	c.Assert(err, check.IsNil)

	err = suite.Manager.GroupStore.Insert(ctx, group1Resource)
	c.Assert(err, check.IsNil)
	group1Id := resourceValueAt(group1Resource, "id").(string)

	group2 := getSampleGroup()
	group2.DisplayName = "Test Group 2"
	group2Resource, err := group2.Resource()
	c.Assert(err, check.IsNil)

	err = suite.Manager.GroupStore.Insert(ctx, group2Resource)
	c.Assert(err, check.IsNil)
	group2Id := resourceValueAt(group2Resource, "id").(string)

	// Add user to both groups via direct database manipulation
	// (in practice this would be done via SCIM group membership API)
	_, err = suite.DB.Raw().ExecContext(ctx,
		`INSERT INTO groups_licensed_users (user_id, group_id) 
		 SELECT $1, g.id FROM groups g WHERE g.uuid = $2`,
		userId, group1Id)
	c.Assert(err, check.IsNil)

	_, err = suite.DB.Raw().ExecContext(ctx,
		`INSERT INTO groups_licensed_users (user_id, group_id) 
		 SELECT $1, g.id FROM groups g WHERE g.uuid = $2`,
		userId, group2Id)
	c.Assert(err, check.IsNil)

	// Fetch user again and verify groups are included
	userWithGroups, err := suite.DB.Get(ctx, userId, nil)
	c.Assert(err, check.IsNil)

	groups = resourceValueAt(userWithGroups, "groups")
	c.Assert(groups, check.NotNil)

	groupsArray, ok := groups.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(groupsArray), check.Equals, 2)

	// Verify group details (order may vary due to SQL ordering)
	foundGroup1 := false
	foundGroup2 := false

	for _, g := range groupsArray {
		groupData, ok := g.(map[string]interface{})
		c.Assert(ok, check.Equals, true)

		groupValue := groupData["value"].(string)
		if groupValue == group1Id {
			foundGroup1 = true
			c.Check(groupData["display"], check.Equals, "Test Group 1")
			c.Check(groupData["type"], check.Equals, "direct")
			c.Check(groupData["$ref"], check.Equals, "/Groups/"+group1Id)
		} else if groupValue == group2Id {
			foundGroup2 = true
			c.Check(groupData["display"], check.Equals, "Test Group 2")
			c.Check(groupData["type"], check.Equals, "direct")
			c.Check(groupData["$ref"], check.Equals, "/Groups/"+group2Id)
		}
	}

	c.Check(foundGroup1, check.Equals, true)
	c.Check(foundGroup2, check.Equals, true)
}

// TestUserGroupMembershipInQuery tests that groups are included when querying users
func (suite *UserStoreSuite) TestUserGroupMembershipInQuery(c *check.C) {
	ctx := context.TODO()

	// Create a test user
	user := getSampleUser()
	user.UserName = "queryuser@example.com"
	user.Email = "queryuser@example.com"

	userResource, err := user.Resource()
	c.Assert(err, check.IsNil)

	err = suite.DB.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	userId := resourceValueAt(userResource, "id").(string)

	// Create a test group
	group := getSampleGroup()
	group.DisplayName = "Query Test Group"
	groupResource, err := group.Resource()
	c.Assert(err, check.IsNil)

	err = suite.Manager.GroupStore.Insert(ctx, groupResource)
	c.Assert(err, check.IsNil)
	groupId := resourceValueAt(groupResource, "id").(string)

	// Add user to group
	_, err = suite.DB.Raw().ExecContext(ctx,
		`INSERT INTO groups_licensed_users (user_id, group_id) 
		 SELECT $1, g.id FROM groups g WHERE g.uuid = $2`,
		userId, groupId)
	c.Assert(err, check.IsNil)

	// Query all users and verify groups are included
	users, err := suite.DB.Query(ctx, `userName eq "queryuser@example.com"`, nil, &crud.Pagination{StartIndex: 1, Count: 100}, nil)
	c.Assert(err, check.IsNil)
	c.Check(len(users), check.Equals, 1)

	queriedUser := users[0]
	groups := resourceValueAt(queriedUser, "groups")
	c.Assert(groups, check.NotNil)

	groupsArray, ok := groups.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(groupsArray), check.Equals, 1)

	groupData, ok := groupsArray[0].(map[string]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(groupData["value"], check.Equals, groupId)
	c.Check(groupData["display"], check.Equals, "Query Test Group")
	c.Check(groupData["type"], check.Equals, "direct")
	c.Check(groupData["$ref"], check.Equals, "/Groups/"+groupId)
}

// TestUserGroupMembershipInCount tests that groups work with Count operations
func (suite *UserStoreSuite) TestUserGroupMembershipInCount(c *check.C) {
	ctx := context.TODO()

	// Create a test user
	user := getSampleUser()
	user.UserName = "countuser@example.com"
	user.Email = "countuser@example.com"

	userResource, err := user.Resource()
	c.Assert(err, check.IsNil)

	err = suite.DB.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	userId := resourceValueAt(userResource, "id").(string)

	// Create a test group
	group := getSampleGroup()
	group.DisplayName = "Count Test Group"
	groupResource, err := group.Resource()
	c.Assert(err, check.IsNil)

	err = suite.Manager.GroupStore.Insert(ctx, groupResource)
	c.Assert(err, check.IsNil)
	groupId := resourceValueAt(groupResource, "id").(string)

	// Add user to group
	_, err = suite.DB.Raw().ExecContext(ctx,
		`INSERT INTO groups_licensed_users (user_id, group_id) 
		 SELECT $1, g.id FROM groups g WHERE g.uuid = $2`,
		userId, groupId)
	c.Assert(err, check.IsNil)

	// Test count operation (this should not fail even though it loads groups internally)
	count, err := suite.DB.Count(ctx, `userName eq "countuser@example.com"`)
	c.Assert(err, check.IsNil)
	c.Check(count, check.Equals, 1)

	// Test count with filter that might match our user
	count, err = suite.DB.Count(ctx, `userName eq "countuser@example.com"`)
	c.Assert(err, check.IsNil)
	c.Check(count, check.Equals, 1)
}

// TestUserGroupMembershipRemoval tests that removing group membership works
func (suite *UserStoreSuite) TestUserGroupMembershipRemoval(c *check.C) {
	ctx := context.TODO()

	// Create a test user
	user := getSampleUser()
	user.UserName = "removeuser@example.com"
	user.Email = "removeuser@example.com"

	userResource, err := user.Resource()
	c.Assert(err, check.IsNil)

	err = suite.DB.Insert(ctx, userResource)
	c.Assert(err, check.IsNil)

	userId := resourceValueAt(userResource, "id").(string)

	// Create a test group
	group := getSampleGroup()
	group.DisplayName = "Remove Test Group"
	groupResource, err := group.Resource()
	c.Assert(err, check.IsNil)

	err = suite.Manager.GroupStore.Insert(ctx, groupResource)
	c.Assert(err, check.IsNil)
	groupId := resourceValueAt(groupResource, "id").(string)

	// Add user to group
	_, err = suite.DB.Raw().ExecContext(ctx,
		`INSERT INTO groups_licensed_users (user_id, group_id) 
		 SELECT $1, g.id FROM groups g WHERE g.uuid = $2`,
		userId, groupId)
	c.Assert(err, check.IsNil)

	// Verify user has the group
	userWithGroups, err := suite.DB.Get(ctx, userId, nil)
	c.Assert(err, check.IsNil)

	groups := resourceValueAt(userWithGroups, "groups")
	c.Assert(groups, check.NotNil)
	groupsArray, ok := groups.([]interface{})
	c.Assert(ok, check.Equals, true)
	c.Check(len(groupsArray), check.Equals, 1)

	// Remove user from group
	_, err = suite.DB.Raw().ExecContext(ctx,
		`DELETE FROM groups_licensed_users WHERE user_id = $1 AND group_id = (
			SELECT id FROM groups WHERE uuid = $2
		)`,
		userId, groupId)
	c.Assert(err, check.IsNil)

	// Verify user no longer has groups
	userWithoutGroups, err := suite.DB.Get(ctx, userId, nil)
	c.Assert(err, check.IsNil)

	groups = resourceValueAt(userWithoutGroups, "groups")
	// Groups should either be nil or an empty array
	if groups != nil {
		groupsArray, ok := groups.([]interface{})
		c.Assert(ok, check.Equals, true)
		c.Check(len(groupsArray), check.Equals, 0)
	}
}

func TestUserStore(t *testing.T) {
	// Test with in-memory SQLite
	manager, err := NewInMemoryStoreManager()
	if err != nil {
		t.Fatalf("failed to set up in-memory store manager: %v", err)
	}
	defer manager.Close()
	if err = manager.InitializeSchema(); err != nil {
		t.Fatalf("failed to initialize schema: %v", err)
	}
	_ = check.Suite(&UserStoreSuite{Manager: manager, DB: manager.UserStore})

	// Test with PostgreSQL
	cfg := testPostgresConfig()
	managerPg, err := NewStoreManager(cfg)
	if err != nil {
		t.Fatalf("failed to set up postgres store manager: %v", err)
	}
	defer managerPg.Close()
	if err = managerPg.DB.Ping(); err == nil {
		// Only bomb during the bootstrap phase if the database is
		// actually accessible; we'll officially skip tests later on if
		// not.
		if err = managerPg.InitializeSchema(); err != nil {
			t.Fatalf("failed to initialize postgres schema: %v", err)
		}
	}
	_ = check.Suite(&UserStoreSuite{Manager: managerPg, DB: managerPg.UserStore})
	check.TestingT(t)
}

func TestUserStoreHomeDirectories(t *testing.T) {
	opt := &Options{
		DBOptions: common.DBOptions{Provider: "memory"},
		MkHomeDir: true,
	}
	manager, err := NewStoreManager(opt)
	if err != nil {
		t.Fatalf("failed to set up store manager: %v", err)
	}
	defer manager.Close()
	if err = manager.InitializeSchema(); err != nil {
		t.Fatalf("failed to initialize schema: %v", err)
	}
	db := manager.UserStore
	// Confirm that Insert() fails on invalid home directories.
	sampleUser := getSampleUser()
	sampleUser.HomeDirectory = "relative/path"
	err = db.Insert(context.TODO(), sampleUser.MustResource())
	if err == nil {
		t.Errorf("expected an error, got none")
	}
	// Confirm that Insert() creates home directories.
	sampleUser = getSampleUser()
	sampleUser.UserID = int64(os.Getuid())
	sampleUser.HomeDirectory = t.TempDir() + "/test.user"
	resource := sampleUser.MustResource()
	err = db.Insert(context.TODO(), resource)
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	if _, err = os.Stat(sampleUser.HomeDirectory); err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	// Confirm that Replace() can rename home directories.
	replacement := resource.Clone()
	newHome := t.TempDir() + "/moved"
	err = replaceValueAt(replacement, newHome,
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User",
		"homeDirectory")
	if err != nil {
		t.Fatalf("expected no error, got: %v", err)
	}
	err = db.Replace(context.TODO(), resource, replacement)
	if err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	if _, err = os.Stat(newHome); err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
	// Unless, of course, that new name is invalid (say, it already exists).
	invalid := replacement.Clone()
	err = replaceValueAt(invalid, t.TempDir(),
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User",
		"homeDirectory")
	if err != nil {
		t.Fatalf("expected no error, got: %v", err)
	}
	err = db.Replace(context.TODO(), replacement, invalid)
	if err == nil {
		t.Errorf("expected an error, got none")
	}
	if _, err = os.Stat(newHome); err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
}

func testPostgresConfig() *Options {
	host := os.Getenv("RSTUDIO_TEST_DB_HOST")
	if host == "" {
		host = "localhost"
	}
	db := os.Getenv("RSTUDIO_TEST_DB_NAME")
	if db == "" {
		db = "rstudio_test"
	}
	user := os.Getenv("RSTUDIO_TEST_DB_USER")
	if user == "" {
		user = "postgres"
	}
	pass := os.Getenv("RSTUDIO_TEST_DB_PASS")
	if pass == "" {
		pass = "postgres"
	}
	return &Options{
		DBOptions: common.DBOptions{
			Provider:      "postgresql",
			Database:      db,
			Username:      user,
			ConnectionStr: fmt.Sprintf("host=%s dbname=%s user=%s", host, db, user),
			ReadPass:      common.None,
			Password:      pass,
		},
		MkHomeDir: false,
	}
}

func checkResourceArrayEquality(c *check.C, a []*prop.Resource, b []*prop.Resource) {
	c.Assert(a, check.HasLen, len(b))
	for i, res := range a {
		c.Assert(res.Hash(), check.Equals, b[i].Hash())
	}
}

func replaceValueAt(p *prop.Resource, value any, keys ...string) error {
	cursor := p.Navigator()
	if len(keys) == 0 {
		return p.Navigator().Replace(value).Error()
	}
	for _, key := range keys {
		cursor = cursor.Dot(key)
	}
	return cursor.Replace(value).Error()
}
