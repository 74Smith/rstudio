/*
 * resource_cache.go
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
	"sync"

	"github.com/imulab/go-scim/pkg/v2/prop"
)

type ResourceCache struct {
	cache      map[string][]*prop.Resource
	countCache map[string]int
	mut        sync.Mutex
}

func NewResourceCache() *ResourceCache {
	return &ResourceCache{
		cache:      make(map[string][]*prop.Resource),
		countCache: make(map[string]int),
	}
}

func (cache *ResourceCache) GetResources(filter string) ([]*prop.Resource, bool) {
	cache.mut.Lock()
	defer cache.mut.Unlock()
	if resources, ok := cache.cache[filter]; ok {
		return resources, ok
	}
	return nil, false
}

func (cache *ResourceCache) SetResources(filter string, resources []*prop.Resource) {
	cache.mut.Lock()
	defer cache.mut.Unlock()
	cache.cache[filter] = resources
}

func (cache *ResourceCache) GetCount(filter string) (int, bool) {
	cache.mut.Lock()
	defer cache.mut.Unlock()
	if count, ok := cache.countCache[filter]; ok {
		return count, ok
	}
	return 0, false
}

func (cache *ResourceCache) SetCount(filter string, count int) {
	cache.mut.Lock()
	defer cache.mut.Unlock()
	cache.countCache[filter] = count
}

func (cache *ResourceCache) Clear() {
	cache.mut.Lock()
	defer cache.mut.Unlock()
	cache.cache = make(map[string][]*prop.Resource)
	cache.countCache = make(map[string]int)
}
