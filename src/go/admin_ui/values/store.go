/*
 * store.go
 *
 * Copyright (C) 2025 by Posit Software, PBC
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
package values

import (
	"fmt"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
)

type UnprocessedSection struct {
	Schema  *schema.SectionSchema
	Section *Section
}

type Store interface {
	LoadFromSource(section *Section, sectionSchema *schema.SectionSchema) ([]UnprocessedSection, error)
	SaveToSource(section *Section, sectionSchema *schema.SectionSchema) error
}

type StoreFactory interface {
	NewStore(source string) (Store, error)
}

type DefaultStoreFactory struct{}

func (f *DefaultStoreFactory) NewStore(source string) (Store, error) {
	switch source {
	case "launcher.kubernetes.profiles.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "launcher.kubernetes.resources.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "launcher.slurm.profiles.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "launcher.slurm.resources.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "launcher.local.profiles.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "launcher.local.resources.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "database.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "audit-database.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "databricks.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "snowflake.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	case "oauth-clients.conf":
		return &IniStore{source: source, pathResolver: &DefaultPathResolver{}}, nil
	default:
		return nil, fmt.Errorf("unknown source: %s", source)
	}
}
