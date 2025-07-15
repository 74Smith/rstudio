/*
 * schemas.go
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
	"embed"
	"encoding/json"
	"fmt"
	"io/fs"
	"strings"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/spec"
)

const UserExtURI = "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
const GroupExtURI = "urn:rstudio:params:scim:schemas:extension:workbench:1.0:Group"

var (
	//go:embed schemas/*
	schemas embed.FS
	//go:embed user_resource_type.json
	userResourceTypeBytes []byte
	//go:embed group_resource_type.json
	groupResourceTypeBytes []byte
	userResourceType       = &spec.ResourceType{}
	groupResourceType      = &spec.ResourceType{}
)

func UserResourceType() *spec.ResourceType {
	return userResourceType
}

func GroupResourceType() *spec.ResourceType {
	return groupResourceType
}

func init() {
	// Register all the embedded schemas. This will panic instead of
	// erroring (since all errors would be programmer errors in this case)
	// so we ignore the return value.
	_ = fs.WalkDir(schemas, ".", func(path string, d fs.DirEntry, err error) error {
		mustRegisterSchemaAtPath(schemas, path)
		return nil
	})

	// Read in resource types.
	err := userResourceType.UnmarshalJSON(userResourceTypeBytes)
	if err != nil {
		panic(fmt.Sprintf("decoding user_resource_type.json: %v", err))
	}
	crud.Register(userResourceType)

	err = groupResourceType.UnmarshalJSON(groupResourceTypeBytes)
	if err != nil {
		panic(fmt.Sprintf("decoding group_resource_type.json: %v", err))
	}
	crud.Register(groupResourceType)
}

// mustRegisterSchemaAtPath reads the JSON-encoded schema file at path and
// registers it in the global registry. I/O or JSON-related errors will cause a
// panic.
func mustRegisterSchemaAtPath(fsys fs.FS, path string) {
	// Ignore non-json files that may have ended up in the directory by
	// accident.
	if !strings.HasSuffix(path, "json") {
		return
	}
	f, err := fsys.Open(path)
	if err != nil {
		panic(fmt.Sprintf("failed to open schema file: %v", err))
	}
	schema := spec.Schema{}
	err = json.NewDecoder(f).Decode(&schema)
	if err != nil {
		panic(fmt.Sprintf("failed to decode schema file: %v", err))
	}
	spec.Schemas().Register(&schema)
}
