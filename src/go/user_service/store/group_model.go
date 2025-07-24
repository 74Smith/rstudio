/*
 * sql_group.go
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

	"github.com/imulab/go-scim/pkg/v2/facade"
	"github.com/imulab/go-scim/pkg/v2/prop"
)

type sqlGroup struct {
	ID      string `scim:"id"`
	Version string `scim:"meta.version"`
	// DisplayName is the human-readable name for the group.
	DisplayName string `scim:"displayName"`
	// Members are handled manually in the Resource() and newGroupFromResource() methods.
	// This is because complex multi-valued attributes with references can't be captured by the facade.
	Members []GroupMember
	// These are custom attributes for Workbench.
	GroupID   int64  `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group:posixGroupId"`
	POSIXName string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group:posixGroupName"`
	// Handle go-scim's Unix timestamp obsession.
	CreatedInt      int64 `scim:"meta.created"`
	LastModifiedInt int64 `scim:"meta.lastModified"`
}

type GroupMember struct {
	// The identifier of the User
	Value string `json:"value"`
	// A human-readable name for the user.
	Display string `json:"display"`
	// Url to the User resource.
	Ref string `json:"$ref,omitempty"`
	// The posix name of the user.
	PosixUserName string `json:"posixUserName,omitempty"`
}

func newGroupFromResource(r *prop.Resource) (*sqlGroup, error) {
	var g sqlGroup
	err := facade.Import(r, &g)
	if err != nil {
		return nil, fmt.Errorf("facade: %w", err)
	}

	// We need to extract the members from the members attribute. The members
	// are not captured by the facade because complex multi-valued attributes with references
	// will cause the import to panic.
	// Parse core members
	nav := r.Navigator()
	if nav.Dot("members").HasError() {
		return nil, nav.Error()
	}
	if !nav.Current().IsUnassigned() {
		nav.ForEachChild(func(index int, child prop.Property) error {
			memberMap, ok := child.Raw().(map[string]interface{})
			if ok {
				member := GroupMember{}
				if value, exists := memberMap["value"]; exists {
					if valueStr, ok := value.(string); ok {
						member.Value = valueStr
					}
				}
				if display, exists := memberMap["display"]; exists {
					if displayStr, ok := display.(string); ok {
						member.Display = displayStr
					}
				}
				if ref, exists := memberMap["$ref"]; exists {
					if refStr, ok := ref.(string); ok {
						member.Ref = refStr
					}
				}
				// posixUserName will be filled from extension below
				g.Members = append(g.Members, member)
			}
			return nil
		})
	}

	// Parse extension members and merge posixUserName into core members
	extNav := r.Navigator()
	extNav.Retract() // Ensure we're at the root before navigating to extension
	fmt.Printf("[DEBUG] Entering extension member merge block\n")
	if !extNav.Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group").HasError() && !extNav.Current().IsUnassigned() {
		if !extNav.Dot("members").HasError() && !extNav.Current().IsUnassigned() {
			fmt.Printf("[DEBUG] Extension members found, parsing...\n")
			extNav.ForEachChild(func(index int, child prop.Property) error {
				memberMap, ok := child.Raw().(map[string]interface{})
				if ok {
					fmt.Printf("[DEBUG] Extension member %d: %+v\n", index, memberMap)
					var extValue, extPosix string
					if value, exists := memberMap["value"]; exists {
						if valueStr, ok := value.(string); ok {
							extValue = valueStr
						}
					}
					if posixUserName, exists := memberMap["posixUserName"]; exists {
						if posixUserNameStr, ok := posixUserName.(string); ok {
							extPosix = posixUserNameStr
						}
					}
					// Set posixUserName for any matching member if extension member has the field
					if extValue != "" {
						for i := range g.Members {
							if g.Members[i].Value == extValue {
								fmt.Printf("[DEBUG] Found matching core member for value '%s', setting posixUserName='%s'\n", extValue, extPosix)
								if _, exists := memberMap["posixUserName"]; exists {
									g.Members[i].PosixUserName = extPosix
								}
								break
							}
						}
					}
				}
				return nil
			})
		}
	}

	return &g, nil
}

func (g *sqlGroup) MustResource() *prop.Resource {
	resource, err := g.Resource()
	if err != nil {
		panic(err)
	}
	return resource
}

func (g *sqlGroup) Resource() (*prop.Resource, error) {
	resource, err := facade.Export(g, GroupResourceType())
	if err != nil {
		return nil, err
	}

	nav := resource.Navigator()

	// We need to set the members attribute manually. The members
	// are not exported by the facade because complex multi-valued attributes with references
	// will cause the export to panic.
	nav.Retract()
	nav.Retract()
	if len(g.Members) > 0 {
		if nav.Dot("members").HasError() {
			return nil, nav.Error()
		}
		members := make([]interface{}, len(g.Members))
		for i, member := range g.Members {
			memberMap := map[string]interface{}{
				"value": member.Value,
			}
			if member.Display != "" {
				memberMap["display"] = member.Display
			}
			if member.Ref != "" {
				memberMap["$ref"] = member.Ref
			}
			if member.PosixUserName != "" {
				memberMap["posixUserName"] = member.PosixUserName
			}
			members[i] = memberMap
		}
		if nav.Replace(members).HasError() {
			return nil, nav.Error()
		}
	}
	nav.Retract()

	// Set extension members array
	if len(g.Members) > 0 {
		extNav := resource.Navigator()
		if extNav.Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group").HasError() {
			extNav.Replace(map[string]interface{}{})
			extNav.Dot("urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group")
		}
		if extNav.Dot("members").HasError() {
			extNav.Replace([]interface{}{})
			extNav.Dot("members")
		}
		extMembers := make([]interface{}, len(g.Members))
		for i, member := range g.Members {
			memberMap := map[string]interface{}{
				"value":         member.Value,
				"display":       member.Display,
				"$ref":          member.Ref,
				"posixUserName": member.PosixUserName,
			}
			extMembers[i] = memberMap
		}
		if extNav.Replace(extMembers).HasError() {
			return nil, extNav.Error()
		}
	}

	// We don't actually store the meta.location attribute in the database,
	// we compute it when requested instead.
	if nav.Dot("meta").HasError() {
		return nil, nav.Error()
	}
	if nav.Dot("location").HasError() {
		return nil, nav.Error()
	}

	location := GroupResourceType().Endpoint() + "/" + g.ID
	return resource, nav.Replace(location).Error()
}
