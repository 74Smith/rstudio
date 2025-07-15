/*
 * query_optimizer_test.go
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
	"fmt"
	"testing"

	"gopkg.in/check.v1"
)

type OptimizerSuite struct{}

func (s *OptimizerSuite) TestOptimizePosixNameQuery(c *check.C) {
	filter := fmt.Sprintf("%s:posixUserName eq \"test.user\"", UserExtURI)
	queryClause, ok := OptimizeQuery(filter)
	c.Assert(ok, check.Equals, true)
	c.Assert(queryClause, check.Equals, "posix_name = 'test.user'")
}

func (s *OptimizerSuite) TestOptimizePosixUserIdQuery(c *check.C) {
	filter := fmt.Sprintf("%s:posixUserId eq \"1000\"", UserExtURI)
	queryClause, ok := OptimizeQuery(filter)
	c.Assert(ok, check.Equals, true)
	c.Assert(queryClause, check.Equals, "user_id = 1000")
}

func (s *OptimizerSuite) TestOptimizeNonOptimizableQuery(c *check.C) {
	filter := fmt.Sprintf("%s:posixUserName eq \"test.user\" and admin eq true", UserExtURI)
	queryClause, ok := OptimizeQuery(filter)
	c.Assert(ok, check.Equals, false)
	c.Assert(queryClause, check.Equals, "")
}

func (s *OptimizerSuite) TestOptimizeNonEqQuery(c *check.C) {
	filter := fmt.Sprintf("%s:posixUserName ne \"test.user\"", UserExtURI)
	queryClause, ok := OptimizeQuery(filter)
	c.Assert(ok, check.Equals, false)
	c.Assert(queryClause, check.Equals, "")
}

func (s *OptimizerSuite) TestOptimizeNonPosixQuery(c *check.C) {
	filter := "userName eq \"test.user\""
	queryClause, ok := OptimizeQuery(filter)
	c.Assert(ok, check.Equals, false)
	c.Assert(queryClause, check.Equals, "")
}

func TestOptimizer(t *testing.T) {
	_ = check.Suite(&OptimizerSuite{})
}
