/*
 * values.go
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
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
)

type Field struct {
	Key        string       `json:"key"`
	Rename     string       `json:"rename,omitempty"`
	Remove     bool         `json:"remove,omitempty"`
	Version    string       `json:"version,omitempty"`
	FieldValue schema.Value `json:"value"`
}

type Section struct {
	Key      string     `json:"key"`
	Rename   string     `json:"rename,omitempty"`
	Remove   bool       `json:"remove,omitempty"`
	Fields   []*Field   `json:"fields,omitempty"`
	Sections []*Section `json:"sections,omitempty"`
}

type Config struct {
	Key          string     `json:"key"`
	Sections     []*Section `json:"sections"`
	storeFactory StoreFactory
}

func (c *Config) LoadSections(sectionSchema schema.SectionSchema) (*Section, error) {
	root := &Section{}
	err := c.SectionVisitor(sectionSchema, root)
	if err != nil {
		return nil, err
	}
	return root, nil
}

func (c *Config) SectionVisitor(sectionSchema schema.SectionSchema, section *Section) error {
	if sectionSchema.Source != "" {
		store, err := c.storeFactory.NewStore(sectionSchema.Source)
		if err != nil {
			return err
		}
		unprocessed, err := store.LoadFromSource(section, sectionSchema)
		if err != nil {
			return err
		}
		for _, unprocessedSection := range unprocessed {
			err := c.SectionVisitor(unprocessedSection.Schema, unprocessedSection.Section)
			if err != nil {
				return err
			}
		}
		return nil
	}

	section.Key = sectionSchema.Key
	for _, childSchema := range sectionSchema.Sections {
		childSection := &Section{}
		err := c.SectionVisitor(childSchema, childSection)
		if err != nil {
			return err
		}
		section.Sections = append(section.Sections, childSection)
	}

	return nil
}

func NewConfig(schema *schema.ConfigSchema, storeFactory StoreFactory) (*Config, error) {
	config := &Config{Key: schema.Key, storeFactory: storeFactory}

	for _, sec := range schema.Sections {
		section, err := config.LoadSections(sec)
		if err != nil {
			return nil, err
		}
		config.Sections = append(config.Sections, section)
	}
	return config, nil
}
