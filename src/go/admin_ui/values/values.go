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
	"encoding/json"
	"fmt"
	"log/slog"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values/validation_errors"
)

type Field struct {
	Key              string                               `json:"key"`
	Remove           bool                                 `json:"remove,omitempty"`
	Version          string                               `json:"version,omitempty"`
	FieldValue       schema.Value                         `json:"value"`
	ValidationErrors []*validation_errors.ValidationError `json:"errors,omitempty"`
}

func (f *Field) UnmarshalJSON(data []byte) error {
	type Alias Field
	aux := &struct {
		FieldValue json.RawMessage `json:"value"`
		*Alias
	}{
		Alias: (*Alias)(f),
	}
	if err := json.Unmarshal(data, &aux); err != nil {
		return err
	}
	if aux.FieldValue == nil {
		return nil
	}

	var list []string
	if err := json.Unmarshal(aux.FieldValue, &list); err == nil {
		f.FieldValue = schema.StringListValue{Value: list}
		return nil
	}

	var float float64
	if err := json.Unmarshal(aux.FieldValue, &float); err == nil {
		f.FieldValue = schema.FloatValue{Value: float}
		return nil
	}

	var boolValue bool
	if err := json.Unmarshal(aux.FieldValue, &boolValue); err == nil {
		f.FieldValue = schema.BoolValue{Value: boolValue}
		return nil
	}

	var str string
	if err := json.Unmarshal(aux.FieldValue, &str); err == nil {
		f.FieldValue = schema.StringValue{Value: str}
		return nil
	}

	return fmt.Errorf("unable to unmarshal field value")

}

type Section struct {
	Key              string                               `json:"key"`
	Rename           string                               `json:"rename,omitempty"`
	Remove           bool                                 `json:"remove,omitempty"`
	Version          string                               `json:"version,omitempty"`
	Fields           []*Field                             `json:"fields,omitempty"`
	Sections         []*Section                           `json:"sections,omitempty"`
	ValidationErrors []*validation_errors.ValidationError `json:"errors,omitempty"`
	oldKey           string                               // Internal use only, referenced by the store for renaming
}

type Config struct {
	RootSection  *Section `json:"sections"`
	storeFactory StoreFactory
}

func (c *Config) LoadSections(sectionSchema *schema.SectionSchema) (*Section, error) {
	root := &Section{}
	err := c.sectionVisitor(sectionSchema, root)
	if err != nil {
		return nil, err
	}
	return root, nil
}

func (c *Config) SaveSections(sectionSchema *schema.SectionSchema) error {
	return c.saveSectionVisitor(c.RootSection, sectionSchema)
}

func (c *Config) sectionVisitor(sectionSchema *schema.SectionSchema, section *Section) error {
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
			err := c.sectionVisitor(unprocessedSection.Schema, unprocessedSection.Section)
			if err != nil {
				return err
			}
		}
		return nil
	}

	section.Key = sectionSchema.Key
	for _, childSchema := range sectionSchema.Sections {
		childSection := &Section{}
		err := c.sectionVisitor(&childSchema, childSection)
		if err != nil {
			return err
		}
		section.Sections = append(section.Sections, childSection)
	}

	return nil
}

func (c *Config) saveSectionVisitor(section *Section, sectionSchema *schema.SectionSchema) error {
	if sectionSchema.Source != "" {
		store, err := c.storeFactory.NewStore(sectionSchema.Source)
		if err != nil {
			return err
		}
		err = store.SaveToSource(section, sectionSchema)
		if err != nil {
			return err
		}
	}

	sectionSchemaMap := make(map[string]*schema.SectionSchema)
	for _, childSchema := range sectionSchema.Sections {
		sectionSchemaMap[childSchema.Key] = &childSchema
	}

	for _, childSection := range section.Sections {
		childSchema, ok := sectionSchemaMap[childSection.Key]
		if !ok {
			// check for a multi-valued section
			childSchema, ok = sectionSchemaMap[""]
			if !ok {
				// this should never happen, but log and error and continue
				slog.Error("Section not found in schema", "section", childSection.Key)
				continue
			}
		}
		err := c.saveSectionVisitor(childSection, childSchema)
		if err != nil {
			return err
		}
	}

	return nil
}

func NewConfig(schema *schema.SectionSchema, storeFactory StoreFactory) (*Config, error) {
	config := &Config{storeFactory: storeFactory}
	var err error
	config.RootSection, err = config.LoadSections(schema)
	if err != nil {
		return nil, err
	}
	return config, nil
}
