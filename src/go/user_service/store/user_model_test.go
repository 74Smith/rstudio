/*
 * sql_user_test.go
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

	scimJson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
)

func TestMinimalResourceFromJson(t *testing.T) {
	userJson := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:User"],
		"userName": "test.user@test.com"
	}`
	user := prop.NewResource(UserResourceType())
	err := scimJson.Deserialize([]byte(userJson), user)
	if err != nil {
		t.Fatalf("Failed to deserialize JSON: %v", err)
	}
	if user.Navigator().Dot("userName").Current().Raw().(string) != "test.user@test.com" {
		t.Errorf("Expected userName to be 'test.user@test.com', got %v", user.Navigator().Dot("userName").Current().Raw())
	}
	u, err := newUserFromResource(user)
	if err != nil {
		t.Fatalf("Failed to create user from resource: %v", err)
	}
	if u.UserName != "test.user@test.com" {
		t.Errorf("Expected UserName to be 'test.user@test.com', got %s", u.UserName)
	}
}

func TestResourceFromJson(t *testing.T) {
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
	if err != nil {
		t.Fatalf("Failed to deserialize JSON: %v", err)
	}
	u, err := newUserFromResource(user)
	if err != nil {
		t.Fatalf("Failed to create user from resource: %v", err)
	}
	if u.UserName != "test.user@test.com" {
		t.Errorf("Expected UserName to be 'test.user@test.com', got %s", u.UserName)
	}
	if *u.DisplayName != "Test User" {
		t.Errorf("Expected DisplayName to be 'Test User', got %s", *u.DisplayName)
	}
	if !u.Active {
		t.Errorf("Expected Active to be true, got %v", u.Active)
	}
	if u.Email != "test.user@test.com" {
		t.Errorf("Expected Email to be 'test.user@test.com', got %s", u.Email)
	}

	r, err := u.Resource()
	if err != nil {
		t.Fatalf("Failed to convert user to resource: %v", err)
	}
	if r.Navigator().Dot("userName").Current().Raw().(string) != u.UserName {
		t.Errorf("Expected userName to match, got %v", r.Navigator().Dot("userName").Current().Raw())
	}
	if r.Navigator().Dot("displayName").Current().Raw().(string) != *u.DisplayName {
		t.Errorf("Expected displayName to match, got %v", r.Navigator().Dot("displayName").Current().Raw())
	}
	if r.Navigator().Dot("active").Current().Raw().(bool) != u.Active {
		t.Errorf("Expected active to match, got %v", r.Navigator().Dot("active").Current().Raw())
	}
	if r.Navigator().Dot("emails").At(0).Dot("value").Current().Raw().(string) != u.Email {
		t.Errorf("Expected email value to match, got %v", r.Navigator().Dot("emails").At(0).Dot("value").Current().Raw())
	}
	if !r.Navigator().Dot("emails").At(0).Dot("primary").Current().Raw().(bool) {
		t.Errorf("Expected email primary to be true, got %v", r.Navigator().Dot("emails").At(0).Dot("primary").Current().Raw())
	}
	if r.Navigator().Dot("emails").At(0).Dot("type").Current().Raw().(string) != "work" {
		t.Errorf("Expected email type to be 'work', got %v", r.Navigator().Dot("emails").At(0).Dot("type").Current().Raw())
	}
	if r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("posixUserId").Current().Raw().(int64) != int64(1001) {
		t.Errorf("Expected posixUserId to be 1001, got %v", r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("posixUserId").Current().Raw())
	}
	if !r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("admin").Current().Raw().(bool) {
		t.Errorf("Expected admin to be true, got %v", r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("admin").Current().Raw())
	}
	if r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("posixUserName").Current().Raw().(string) != "test" {
		t.Errorf("Expected posixUserName to be 'test', got %v", r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("posixUserName").Current().Raw())
	}
	if r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("homeDirectory").Current().Raw().(string) != "/home/test" {
		t.Errorf("Expected homeDirectory to be '/home/test', got %v", r.Navigator().Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:User").Dot("homeDirectory").Current().Raw())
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
