/*
 * sql_group_test.go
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
	"sort"

	scimJson "github.com/imulab/go-scim/pkg/v2/json"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/stretchr/testify/assert"
	"github.com/stretchr/testify/require"
)

func TestSqlGroup_NewGroupFromResourceMinimal(t *testing.T) {
	// Create a test resource using JSON based on RFC 7643 Figure 6: Example Group JSON Representation
	// (simplified without meta attributes to avoid datetime parsing issues in tests)
	groupJSON := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"id": "e9e30dba-f08f-4109-8486-d5c6a331660a",
		"displayName": "Tour Guides",
		"members": [
			{
				"value": "2819c223-7f76-453a-919d-413861904646",
				"display": "Babs Jensen"
			},
			{
				"value": "902c246b-6245-4190-8e05-00816be7344a",
				"display": "Mandy Pepperidge"
			}
		]
	}`

	resource := prop.NewResource(GroupResourceType())
	err := scimJson.Deserialize([]byte(groupJSON), resource)
	require.NoError(t, err)

	// Convert to sqlGroup
	group, err := newGroupFromResource(resource)
	require.NoError(t, err)

	// Verify basic properties
	assert.Equal(t, "e9e30dba-f08f-4109-8486-d5c6a331660a", group.ID)
	assert.Equal(t, "Tour Guides", group.DisplayName)

	// Verify members - sort them first to ensure consistent order for testing
	assert.Len(t, group.Members, 2)
	
	// Sort members by Value for consistent testing
	sortedMembers := make([]GroupMember, len(group.Members))
	copy(sortedMembers, group.Members)
	sort.Slice(sortedMembers, func(i, j int) bool {
		return sortedMembers[i].Value < sortedMembers[j].Value
	})
	
	// Now test with the sorted members
	assert.Equal(t, "2819c223-7f76-453a-919d-413861904646", sortedMembers[0].Value)
	assert.Equal(t, "Babs Jensen", sortedMembers[0].Display)
	assert.Equal(t, "902c246b-6245-4190-8e05-00816be7344a", sortedMembers[1].Value)
	assert.Equal(t, "Mandy Pepperidge", sortedMembers[1].Display)
}

func TestSqlGroup_NewGroupFromResource(t *testing.T) {
	// Create a test resource using JSON based on RFC 7643 Figure 6: Example Group JSON Representation
	// (simplified without meta attributes to avoid datetime parsing issues in tests)
	groupJSON := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"id": "e9e30dba-f08f-4109-8486-d5c6a331660a",
		"displayName": "Tour Guides",
		"members": [
			{
				"value": "2819c223-7f76-453a-919d-413861904646",
				"display": "Babs Jensen",
				"$ref": "https://example.com/v2/Users/2819c223-7f76-453a-919d-413861904646"
			},
			{
				"value": "902c246b-6245-4190-8e05-00816be7344a",
				"display": "Mandy Pepperidge",
				"$ref": "https://example.com/v2/Users/902c246b-6245-4190-8e05-00816be7344a"
			}
		],
		"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group": {
			"members": [
				{
					"value": "2819c223-7f76-453a-919d-413861904646",
					"$ref": "https://example.com/v2/Users/2819c223-7f76-453a-919d-413861904646",
					"display": "Babs Jensen",
					"posixUserName": "babs"
				},
				{
					"value": "902c246b-6245-4190-8e05-00816be7344a",
					"$ref": "https://example.com/v2/Users/902c246b-6245-4190-8e05-00816be7344a",
					"display": "Mandy Pepperidge",
					"posixUserName": "mandy"
				}
			]
		}
	}`

	resource := prop.NewResource(GroupResourceType())
	err := scimJson.Deserialize([]byte(groupJSON), resource)
	require.NoError(t, err)

	// Convert to sqlGroup
	group, err := newGroupFromResource(resource)
	require.NoError(t, err)

	// Verify basic properties
	assert.Equal(t, "e9e30dba-f08f-4109-8486-d5c6a331660a", group.ID)
	assert.Equal(t, "Tour Guides", group.DisplayName)

	// Verify members - sort them first to ensure consistent order for testing
	assert.Len(t, group.Members, 2)
	
	// Sort members by Value for consistent testing
	sortedMembers := make([]GroupMember, len(group.Members))
	copy(sortedMembers, group.Members)
	sort.Slice(sortedMembers, func(i, j int) bool {
		return sortedMembers[i].Value < sortedMembers[j].Value
	})
	
	// Now test with the sorted members
	assert.Equal(t, "2819c223-7f76-453a-919d-413861904646", sortedMembers[0].Value)
	assert.Equal(t, "Babs Jensen", sortedMembers[0].Display)
	assert.Equal(t, "https://example.com/v2/Users/2819c223-7f76-453a-919d-413861904646", sortedMembers[0].Ref)
	assert.Equal(t, "babs", sortedMembers[0].PosixUserName)

	assert.Equal(t, "902c246b-6245-4190-8e05-00816be7344a", sortedMembers[1].Value)
	assert.Equal(t, "Mandy Pepperidge", sortedMembers[1].Display)
	assert.Equal(t, "https://example.com/v2/Users/902c246b-6245-4190-8e05-00816be7344a", sortedMembers[1].Ref)
	assert.Equal(t, "mandy", sortedMembers[1].PosixUserName)
}

func TestSqlGroup_NewGroupFromResourceWithDuplicateMembers(t *testing.T) {
	// Create a test resource with duplicate member values
	groupJSON := `{
		"schemas": ["urn:ietf:params:scim:schemas:core:2.0:Group"],
		"id": "e9e30dba-f08f-4109-8486-d5c6a331660a",
		"displayName": "Tour Guides",
		"members": [
			{
				"value": "2819c223-7f76-453a-919d-413861904646",
				"display": "Babs Jensen"
			},
			{
				"value": "2819c223-7f76-453a-919d-413861904646",
				"display": "Babs Jensen"
			},
			{
				"value": "902c246b-6245-4190-8e05-00816be7344a",
				"display": "Mandy Pepperidge"
			}
		]
	}`

	resource := prop.NewResource(GroupResourceType())
	err := scimJson.Deserialize([]byte(groupJSON), resource)
	require.NoError(t, err)

	// Convert to sqlGroup
	group, err := newGroupFromResource(resource)
	require.NoError(t, err)

	// Verify basic properties
	assert.Equal(t, "e9e30dba-f08f-4109-8486-d5c6a331660a", group.ID)
	assert.Equal(t, "Tour Guides", group.DisplayName)

	// After our implementation change, duplicates are now deduplicated
	assert.Len(t, group.Members, 2)
}

func TestSqlGroup_Resource(t *testing.T) {
	// Create a test sqlGroup using data similar to RFC 7643 example
	group := &sqlGroup{
		ID:          "e9e30dba-f08f-4109-8486-d5c6a331660a",
		Version:     "W/\"3694e05e9dff592\"",
		DisplayName: "Tour Guides",
		Members: []GroupMember{
			{
				Value:         "2819c223-7f76-453a-919d-413861904646",
				Display:       "Babs Jensen",
				PosixUserName: "babs",
				Ref:           "https://example.com/v2/Users/2819c223-7f76-453a-919d-413861904646",
			},
		},
		GroupID:   1001,
		POSIXName: "tourguides",
	}

	// Convert to resource
	resource, err := group.Resource()
	require.NoError(t, err)

	nav := resource.Navigator()
	// Verify basic properties
	assert.Equal(t, "e9e30dba-f08f-4109-8486-d5c6a331660a", nav.Dot("id").Current().Raw())
	nav.Retract()
	assert.Equal(t, "Tour Guides", nav.Dot("displayName").Current().Raw())

	// Verify members in core namespace
	nav.Retract()
	require.NoError(t, nav.Dot("members").Error())
	assert.False(t, nav.Current().IsUnassigned())

	memberCount := 0
	nav.ForEachChild(func(index int, child prop.Property) error {
		memberMap := child.Raw().(map[string]any)
		if index == 0 {
			assert.Equal(t, "2819c223-7f76-453a-919d-413861904646", memberMap["value"])
			// Type field should not be present when empty, as per SCIM behavior
			_, hasType := memberMap["type"]
			assert.False(t, hasType, "type field should not be present when empty")
			assert.Equal(t, "Babs Jensen", memberMap["display"])
			assert.Equal(t, "https://example.com/v2/Users/2819c223-7f76-453a-919d-413861904646", memberMap["$ref"])
		}
		memberCount++
		return nil
	})
	assert.Equal(t, 1, memberCount)

	// Now check posixUserName in the extension namespace
	extNav := resource.Navigator()
	require.NoError(t, extNav.Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group").Error())
	require.NoError(t, extNav.Dot("members").Error())
	assert.False(t, extNav.Current().IsUnassigned())
	extMemberCount := 0
	extNav.ForEachChild(func(index int, child prop.Property) error {
		memberMap := child.Raw().(map[string]any)
		if index == 0 {
			assert.Equal(t, "babs", memberMap["posixUserName"])
		}
		extMemberCount++
		return nil
	})
	assert.Equal(t, 1, extMemberCount)

	// Verify location is set
	nav.Retract()
	location := nav.Dot("meta").Dot("location").Current().Raw().(string)
	assert.Equal(t, "/Groups/e9e30dba-f08f-4109-8486-d5c6a331660a", location)
}
