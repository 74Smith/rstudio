/*
 * resource_cache_test.go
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
	"testing"

	"github.com/imulab/go-scim/pkg/v2/prop"
	"gopkg.in/check.v1"
)

type RCacheSuite struct {
	cache *ResourceCache
}

func getTestResources(num int) []*prop.Resource {
	resources := make([]*prop.Resource, num)
	for i := 0; i < num; i++ {
		sampleUser := getSampleUser()
		resources[i] = sampleUser.MustResource()
	}
	return resources
}

func (s *RCacheSuite) TestSetGetResources(c *check.C) {
	s.cache.SetResources("test", getTestResources(1))
	s.cache.SetResources("test2", getTestResources(2))
	resources, ok := s.cache.GetResources("test")
	c.Assert(ok, check.Equals, true)
	c.Assert(len(resources), check.Equals, 1)
	res := resources[0]
	nav := res.Navigator()
	c.Assert(nav.HasError(), check.Equals, false)
	c.Assert(nav.Dot("userName").HasError(), check.Equals, false)
	nav.Retract()
	c.Assert(nav.Dot("userName").Current().Raw(), check.Equals, "test.user@okta.local")

	resources, ok = s.cache.GetResources("test2")
	c.Assert(ok, check.Equals, true)
	c.Assert(len(resources), check.Equals, 2)
	for _, res := range resources {
		nav := res.Navigator()
		c.Assert(nav.HasError(), check.Equals, false)
		c.Assert(nav.Dot("userName").HasError(), check.Equals, false)
		nav.Retract()
		c.Assert(nav.Dot("userName").Current().Raw(), check.Equals, "test.user@okta.local")
	}
}

func (s *RCacheSuite) TestSetGetCount(c *check.C) {
	s.cache.SetCount("test", 1)
	s.cache.SetCount("test2", 2)
	count, ok := s.cache.GetCount("test")
	c.Assert(ok, check.Equals, true)
	c.Assert(count, check.Equals, 1)
	count, ok = s.cache.GetCount("test2")
	c.Assert(ok, check.Equals, true)
	c.Assert(count, check.Equals, 2)
}

func (s *RCacheSuite) TestGetResourcesNotFound(c *check.C) {
	_, ok := s.cache.GetResources("test")
	c.Assert(ok, check.Equals, false)
}

func (s *RCacheSuite) TestGetCountNotFound(c *check.C) {
	_, ok := s.cache.GetCount("test")
	c.Assert(ok, check.Equals, false)
}

func (s *RCacheSuite) TestClear(c *check.C) {
	s.cache.SetResources("test", getTestResources(2))
	s.cache.SetCount("test", 1)
	s.cache.SetResources("test2", getTestResources(1))
	s.cache.SetCount("test2", 2)
	s.cache.Clear()
	_, ok := s.cache.GetResources("test")
	c.Assert(ok, check.Equals, false)
	_, ok = s.cache.GetCount("test")
	c.Assert(ok, check.Equals, false)
	_, ok = s.cache.GetResources("test2")
	c.Assert(ok, check.Equals, false)
	_, ok = s.cache.GetCount("test2")
	c.Assert(ok, check.Equals, false)
}

func TestResourceCache(t *testing.T) {
	cache := NewResourceCache()
	_ = check.Suite(&RCacheSuite{cache})
	check.TestingT(t)
}
