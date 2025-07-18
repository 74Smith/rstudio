/*
 * sql_user.go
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

// UserGroup represents a group membership for a user in SCIM format
type UserGroup struct {
	Value   string `json:"value"`   // The group UUID
	Ref     string `json:"$ref"`    // The URI reference to the group
	Display string `json:"display"` // The display name of the group
	Type    string `json:"type"`    // Always "direct" for our implementation
}

type sqlUser struct {
	ID      string `scim:"id"`
	Version string `scim:"meta.version"`
	// This will be whatever we get from the IdP, which is usually (but not
	// always) an email. Workbench currently writes into the licensed_users
	// table the user_name value provided by the IdP, so that's what we must
	// do to match entries. It's possible this can cause issues at some
	// layer that expect the user_name to also be a valid POSIX username.
	// See: https://github.com/rstudio/rstudio-pro/issues/2714
	UserName string `scim:"userName"`
	// The email attribute is handled manually in the Resource() and newUserFromResource() methods.
	// This is because optional complex attributes with a filtered path can't be captured by the facade.
	Email string
	// The groups attribute is also handled manually in the Resource() method since it's a complex multi-valued attribute.
	Groups []UserGroup
	// DisplayName can be used to construct a meaningful GECOS field.
	DisplayName *string `scim:"displayName"`
	// Active is equivalent to "not locked" for Workbench.
	Active bool `scim:"active"`
	// These are custom attributes for Workbench.
	Admin         bool   `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:admin"`
	UserID        int64  `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserId"`
	POSIXName     string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserName"`
	Password      string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:shadowPassword"`
	HomeDirectory string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:homeDirectory"`
	Locked        bool   `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:locked"`
	LastSignIn    string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:lastSignIn"`
	// Handle go-scim's Unix timestamp obsession.
	CreatedInt      int64 `scim:"meta.created"`
	LastModifiedInt int64 `scim:"meta.lastModified"`
}

func newUserFromResource(r *prop.Resource) (*sqlUser, error) {
	var u sqlUser
	err := facade.Import(r, &u)
	if err != nil {
		return nil, fmt.Errorf("facade: %w", err)
	}

	// We need to extract the email from the emails attribute. The email
	// is not captured by the facade because optional attributes that are using
	// a filtered path will cause the import to panic.
	nav := r.Navigator()
	if nav.Dot("emails").HasError() {
		return nil, nav.Error()
	}
	if !nav.Current().IsUnassigned() {
		nav.ForEachChild(func(index int, child prop.Property) error {
			emailMap, ok := child.Raw().(map[string]interface{})
			if ok {
				if emailMap["primary"] == true && emailMap["type"] == "work" {
					email, ok := emailMap["value"].(string)
					if ok {
						u.Email = email
					}
				}
			}
			return nil
		})
	}

	return &u, nil
}

func (u *sqlUser) MustResource() *prop.Resource {
	resource, err := u.Resource()
	if err != nil {
		panic(err)
	}
	return resource
}

func (u *sqlUser) Resource() (*prop.Resource, error) {
	resource, err := facade.Export(u, userResourceType)
	if err != nil {
		return nil, err
	}

	nav := resource.Navigator()

	// We need to set the emails attribute manually. The email
	// is not exported by the facade because optional attributes that are using
	// a filtered path will cause the import to panic.
	nav.Retract()
	nav.Retract()
	if u.Email != "" {
		if nav.Dot("emails").HasError() {
			return nil, nav.Error()
		}
		emails := []interface{}{
			map[string]interface{}{
				"type":    "work",
				"value":   u.Email,
				"primary": true,
			},
		}
		if nav.Replace(emails).HasError() {
			return nil, nav.Error()
		}
	}
	nav.Retract()

	// Set the groups attribute manually if the user has groups
	if len(u.Groups) > 0 {
		if nav.Dot("groups").HasError() {
			return nil, nav.Error()
		}

		groups := make([]interface{}, len(u.Groups))
		for i, group := range u.Groups {
			groups[i] = map[string]interface{}{
				"value":   group.Value,
				"$ref":    group.Ref,
				"display": group.Display,
				"type":    group.Type,
			}
		}

		if nav.Replace(groups).HasError() {
			return nil, nav.Error()
		}
	}
	nav.Retract()

	// We don't actually store the meta.location attribute in the database,
	// we compute it when requested instead.
	if nav.Dot("meta").HasError() {
		return nil, nav.Error()
	}
	if nav.Dot("location").HasError() {
		return nil, nav.Error()
	}

	location := userResourceType.Endpoint() + "/" + u.ID
	return resource, nav.Replace(location).Error()
}
