/*
 * db_test.go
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
	scimJson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/rstudio/rstudio-pro/src/go/common"
	"gopkg.in/check.v1"
)

var (
	sampleDisplayName = "Test User"
	userId            = int64(1000)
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

type DBSuite struct {
	DB *UserStore
}

func (suite *DBSuite) SetUpTest(c *check.C) {
	// Reset the user ID counter.
	userId = int64(1000)
	if err := suite.DB.Raw().Ping(); err != nil {
		c.Skip(fmt.Sprintf("unreachable database: %v", err))
	}
	// Prepopulate the database with 50 users before each test or benchmark.
	for i := 0; i < 50; i++ {
		sampleUser := getSampleUser()
		c.Assert(suite.DB.Insert(context.TODO(),
			sampleUser.MustResource()), check.IsNil)
	}
}

func (suite *DBSuite) TearDownTest(c *check.C) {
	c.Assert(suite.DB.Clear(context.TODO()), check.IsNil)
}

func (suite *DBSuite) TestClear(c *check.C) {
	count, err := suite.DB.Count(context.TODO(), "")
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 50)
	c.Check(suite.DB.Clear(context.TODO()), check.IsNil)
	count, err = suite.DB.Count(context.TODO(), "")
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 0)
}

func (suite *DBSuite) TestInsertion(c *check.C) {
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

func (suite *DBSuite) TestInsertMigration(c *check.C) {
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

func (suite *DBSuite) TestMinimalResourceFromJson(c *check.C) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user@test.com"
	}`
	user := prop.NewResource(UserResourceType())
	err := scimJson.Deserialize([]byte(userJson), user)
	c.Assert(err, check.IsNil)
	c.Assert(user.Navigator().Dot("userName").Current().Raw().(string),
		check.Equals, "test.user@test.com")
	u, err := newUserFromResource(user)
	c.Assert(err, check.IsNil)
	c.Assert(u.UserName, check.Equals, "test.user@test.com")
}

func (suite *DBSuite) TestResourceFromJson(c *check.C) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user@test.com",
		"displayName": "Test User",
		"active": true,
		"emails": [
			{
				"value": "test@test.com",
				"type": "work",
				"primary": false
			},
			{
				"value": "test.user@test.com",
				"type": "work",
				"primary": true
			}
		],
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User":
		{
			"posixUserId": 1001,
			"admin": true,
			"posixUserName": "test",
			"homeDirectory": "/home/test"
		}
	}`
	user := prop.NewResource(UserResourceType())
	err := scimJson.Deserialize([]byte(userJson), user)
	c.Assert(err, check.IsNil)
	u, err := newUserFromResource(user)
	c.Assert(err, check.IsNil)
	c.Check(u.UserName, check.Equals, "test.user@test.com")
	c.Check(*u.DisplayName, check.Equals, "Test User")
	c.Check(u.Active, check.Equals, true)
	c.Check(u.Email, check.Equals, "test.user@test.com")

	r, err := u.Resource()
	c.Assert(err, check.IsNil)
	c.Check(r.Navigator().Dot("userName").Current().Raw().(string), check.Equals, u.UserName)
	c.Check(r.Navigator().Dot("displayName").Current().Raw().(string), check.Equals, *u.DisplayName)
	c.Check(r.Navigator().Dot("active").Current().Raw().(bool), check.Equals, u.Active)
	c.Check(r.Navigator().Dot("emails").At(0).Dot("value").Current().Raw().(string), check.Equals, u.Email)
	c.Check(r.Navigator().Dot("emails").At(0).Dot("primary").Current().Raw().(bool), check.Equals, true)
	c.Check(r.Navigator().Dot("emails").At(0).Dot("type").Current().Raw().(string), check.Equals, "work")
	c.Check(r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("posixUserId").Current().Raw().(int64), check.Equals, int64(1001))
	c.Check(r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("admin").Current().Raw().(bool), check.Equals, true)
	c.Check(r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("posixUserName").Current().Raw().(string), check.Equals, "test")
	c.Check(r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("homeDirectory").Current().Raw().(string), check.Equals, "/home/test")
}

func (suite *DBSuite) BenchmarkInsertion(c *check.C) {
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

func (suite *DBSuite) TestReplacement(c *check.C) {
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

func (suite *DBSuite) BenchmarkReplacement(c *check.C) {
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

func (suit *DBSuite) TestReplacementDuplicateUserId(c *check.C) {
	user1 := sqlUser{
		UserName:  "test.user@okta.local",
		POSIXName: "test.user",
		Active:    true,
		UserID:    20000,
	}
	resource1 := user1.MustResource()
	c.Assert(suit.DB.Insert(context.TODO(), resource1), check.IsNil)

	user2 := sqlUser{
		UserName:  "test.user2@okta.local",
		POSIXName: "test.user2",
		Active:    true,
		UserID:    20001,
	}

	resource2 := user2.MustResource()
	c.Assert(suit.DB.Insert(context.TODO(), resource2), check.IsNil)

	user2Replacement := sqlUser{
		UserName:  "test.user2@okta.local",
		POSIXName: "test.user2",
		Active:    true,
		UserID:    20000,
	}

	resource2Replacement := user2Replacement.MustResource()
	c.Assert(suit.DB.Replace(context.TODO(), resource2, resource2Replacement), check.NotNil)

	user2Replacement = sqlUser{
		UserName:  "test.user2@okta.local",
		POSIXName: "test.user2",
		Active:    true,
		UserID:    20002,
	}

	resource2Replacement = user2Replacement.MustResource()
	c.Assert(suit.DB.Replace(context.TODO(), resource2, resource2Replacement), check.IsNil)
}

func (suite *DBSuite) TestDeletion(c *check.C) {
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

func (suite *DBSuite) TestLockedDeletion(c *check.C) {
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

func (suite *DBSuite) TestBasicQuerying(c *check.C) {
	resources, err := suite.DB.Query(context.TODO(), "", nil, nil, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 50)
	resources, err = suite.DB.Query(context.TODO(), "id ne \"invalid\"", nil,
		nil, nil)
	c.Check(err, check.IsNil)
	c.Check(resources, check.HasLen, 50)
}

func (suite *DBSuite) BenchmarkQueryAll(c *check.C) {
	ctx := context.TODO()
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "", nil, nil, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 50)
	}
}

func (suite *DBSuite) BenchmarkQueryFilter(c *check.C) {
	ctx := context.TODO()
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "id ne \"invalid\"", nil,
			nil, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 50)
	}
}

func (suite *DBSuite) TestQuerySorting(c *check.C) {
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

func (suite *DBSuite) BenchmarkSorting(c *check.C) {
	ctx := context.TODO()
	sort := &crud.Sort{By: "id", Order: crud.SortDesc}
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "", sort, nil, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 50)
	}
}

func (suite *DBSuite) TestQueryPagination(c *check.C) {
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

func (suite *DBSuite) TestQueryPaginationWithFilters(c *check.C) {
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

func (suite *DBSuite) BenchmarkLimitFive(c *check.C) {
	ctx := context.TODO()
	pgn := &crud.Pagination{Count: 5}
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "", nil, pgn, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 5)
	}
}

func (suite *DBSuite) BenchmarkPagination(c *check.C) {
	ctx := context.TODO()
	pgn := &crud.Pagination{StartIndex: 1, Count: 49}
	for i := 0; i < c.N; i++ {
		resources, err := suite.DB.Query(ctx, "", nil, pgn, nil)
		c.Assert(err, check.IsNil)
		c.Assert(resources, check.HasLen, 49)
	}
}

func (suite *DBSuite) TestResourceCacheQuery(c *check.C) {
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

func (suite *DBSuite) TestResourceCacheQueryWithFilter(c *check.C) {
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

func (suite *DBSuite) TestResourceCacheQueryWithSort(c *check.C) {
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

func (suite *DBSuite) TestResourceCacheQueryWithPagination(c *check.C) {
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

func (suite *DBSuite) TestResourceCacheBaseQueryWithFilterSortAndPagination(c *check.C) {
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

func (suite *DBSuite) TestResourceCacheClearOnInsert(c *check.C) {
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

func (suite *DBSuite) TestResourceCacheClearOnReplace(c *check.C) {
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

func (suite *DBSuite) TestResourceCacheCount(c *check.C) {
	ctx := context.TODO()
	fmt.Println("TestResourceCacheCount")
	count, err := suite.DB.Count(ctx, "")
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 50)

	cacheCount, ok := suite.DB.queryResourceCache.GetCount("")
	c.Assert(ok, check.Equals, true)
	c.Assert(count, check.Equals, cacheCount)
}

func (suite *DBSuite) TestResourceCacheCountWithFilter(c *check.C) {
	ctx := context.TODO()
	filter := "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserId gt 1025"
	count, err := suite.DB.Count(ctx, filter)
	c.Assert(err, check.IsNil)
	c.Assert(count, check.Equals, 24)

	cacheCount, ok := suite.DB.queryResourceCache.GetCount(filter)
	c.Assert(ok, check.Equals, true)
	c.Assert(cacheCount, check.Equals, count)
}

func checkResourceArrayEquality(c *check.C, a []*prop.Resource, b []*prop.Resource) {
	c.Assert(a, check.HasLen, len(b))
	for i, res := range a {
		c.Assert(res.Hash(), check.Equals, b[i].Hash())
	}
}

// Helper function for extracting elements of a prop.Resource.
func resourceValueAt(p *prop.Resource, keys ...string) any {
	cursor := p.Navigator()
	if len(keys) == 0 {
		return p.Navigator().Current().Raw()
	}
	for _, key := range keys {
		cursor = cursor.Dot(key)
	}
	return cursor.Current().Raw()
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

func TestUserStore(t *testing.T) {
	db, err := NewInMemoryUserDB()
	if err != nil {
		t.Fatalf("failed to set up sqlite database: %v", err)
	}
	if err = db.Bootstrap(); err != nil {
		t.Fatalf("failed to bootstrap sqlite database: %v", err)
	}
	_ = check.Suite(&DBSuite{db})
	cfg := testPostgresConfig()
	db, err = NewUserDB(cfg)
	if err != nil {
		t.Fatalf("failed to set up postgres database: %v", err)
	}
	if err = db.Raw().Ping(); err == nil {
		// Only bomb during the bootstrap phase if the database is
		// actually accessible; we'll officially skip tests later on if
		// not.
		if err = db.Bootstrap(); err != nil {
			t.Fatalf("failed to bootstrap postgres database: %v", err)
		}
	}
	_ = check.Suite(&DBSuite{db})
	check.TestingT(t)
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

func TestUserStoreHomeDirectories(t *testing.T) {
	opt := &Options{
		DBOptions: common.DBOptions{Provider: "memory"},
		MkHomeDir: true,
	}
	db, err := NewUserDB(opt)
	if err != nil {
		t.Fatalf("failed to set up sqlite database: %v", err)
	}
	if err = db.Bootstrap(); err != nil {
		t.Fatalf("failed to bootstrap sqlite database: %v", err)
	}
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
	err = db.Replace(context.TODO(), replacement, invalid)
	if err == nil {
		t.Errorf("expected an error, got none")
	}
	if _, err = os.Stat(newHome); err != nil {
		t.Errorf("expected no error, got: %v", err)
	}
}
