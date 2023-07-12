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
	"testing"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/satori/go.uuid"
	"gopkg.in/check.v1"
)

var (
	sampleDisplayName = "Test User"
	sampleUser        = sqlUser{
		UserName:    "test.user@okta.local",
		Email:       "test.user@okta.local",
		DisplayName: &sampleDisplayName,
		Active:      true,
	}
)

type DBSuite struct {
	DB *sqlDB
}

func (suite *DBSuite) SetUpTest(c *check.C) {
	// Prepopulate the database with 50 users before each test or benchmark.
	user := sampleUser
	for i := 0; i < 50; i++ {
		user.UID = uuid.NewV4().String()
		c.Assert(suite.DB.Insert(context.TODO(), user.MustResource()),
			check.IsNil)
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
	user := sampleUser
	user.UID = uuid.NewV4().String()
	c.Check(suite.DB.Insert(context.TODO(), user.MustResource()),
		check.IsNil)
	count, err := suite.DB.Count(context.TODO(),
		fmt.Sprintf("id eq \"%s\"", user.UID))
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 1)
	resource, err := suite.DB.Get(context.TODO(), user.UID, nil)
	c.Check(err, check.IsNil)
	c.Check(resourceValueAt(resource, "active").(bool), check.Equals, true)
	c.Check(resourceValueAt(resource, "userName").(string), check.Equals,
		user.UserName)
}

func (suite *DBSuite) BenchmarkInsertion(c *check.C) {
	c.StopTimer()
	ctx := context.TODO()
	user := sampleUser
	for i := 0; i < c.N; i++ {
		user.UID = uuid.NewV4().String()
		resource := user.MustResource()
		c.StartTimer()
		c.Assert(suite.DB.Insert(ctx, resource), check.IsNil)
		c.StopTimer()
	}
}

func (suite *DBSuite) TestReplacement(c *check.C) {
	user := sampleUser
	user.UID = uuid.NewV4().String()
	c.Assert(suite.DB.Insert(context.TODO(), user.MustResource()),
		check.IsNil)
	original, err := suite.DB.Get(context.TODO(), user.UID, nil)
	c.Check(err, check.IsNil)
	user.Active = false
	c.Check(suite.DB.Replace(context.TODO(), original, user.MustResource()),
		check.IsNil)
	replacement, err := suite.DB.Get(context.TODO(), user.UID, nil)
	c.Check(err, check.IsNil)
	c.Check(resourceValueAt(original, "active").(bool), check.Equals, true)
	c.Check(resourceValueAt(replacement, "active").(bool), check.Equals, false)
	c.Check(original.Hash(), check.Not(check.Equals), replacement.Hash())
}

func (suite *DBSuite) BenchmarkReplacement(c *check.C) {
	c.StopTimer()
	ctx := context.TODO()
	user := sampleUser
	user.UID = uuid.NewV4().String()
	c.Assert(suite.DB.Insert(ctx, user.MustResource()), check.IsNil)
	for i := 0; i < c.N; i++ {
		resource, err := suite.DB.Get(context.TODO(), user.UID, nil)
		c.Assert(err, check.IsNil)
		newUser, err := newUserFromResource(resource)
		c.Assert(err, check.IsNil)
		newUser.UID = uuid.NewV4().String() // Not realistic, but easy to generate.
		c.StartTimer()
		c.Assert(suite.DB.Replace(ctx, resource, newUser.MustResource()),
			check.IsNil)
		c.StopTimer()
	}
}

func (suite *DBSuite) TestDeletion(c *check.C) {
	c.ExpectFailure("user deletion is not yet implemented")
	user := sampleUser
	user.UID = uuid.NewV4().String()
	c.Assert(suite.DB.Insert(context.TODO(), user.MustResource()), check.IsNil)
	count, err := suite.DB.Count(context.TODO(),
		fmt.Sprintf("id eq \"%s\"", user.UID))
	c.Check(err, check.IsNil)
	c.Check(count, check.Equals, 1)
	c.Check(suite.DB.Delete(context.TODO(), user.MustResource()),
		check.IsNil)
	count, err = suite.DB.Count(context.TODO(),
		fmt.Sprintf("id eq \"%s\"", user.UID))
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
	c.ExpectFailure("sorting currently duplicates rows")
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
	pgn := &crud.Pagination{Count: 5}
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

func TestSqliteStore(t *testing.T) {
	db, err := NewUserDB(&DBOptions{Provider: "memory"})
	if err != nil {
		t.Fatalf("failed to set up sqlite database: %v", err)
	}
	_ = check.Suite(&DBSuite{db})
	check.TestingT(t)
}
