/*
 * merge_test.go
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
	"slices"
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values/validation_errors"
	"gopkg.in/check.v1"
)

type MergeSuite struct{}

func findField(fields []*Field, key string) *Field {
	idx := slices.IndexFunc(fields, func(f *Field) bool {
		return f.Key == key
	})
	if idx == -1 {
		return nil
	}
	return fields[idx]
}

func findSection(sections []*Section, key string) *Section {
	idx := slices.IndexFunc(sections, func(s *Section) bool {
		return s.Key == key
	})
	if idx == -1 {
		return nil
	}
	return sections[idx]
}

func (s *MergeSuite) TestFieldVersionMismatch(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						Version:    "12345",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						Version:    "54321",
						FieldValue: schema.StringValue{Value: "value1"},
					},
					{
						Key:        "field2",
						Version:    "54321",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						Version:    "54321",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						Version:    "54321",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, true)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)

	section := findSection(config.Sections, "section1")
	c.Assert(section, check.NotNil)
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	fields := section.Fields
	c.Assert(fields, check.HasLen, 1)
	field := findField(fields, "field1")
	c.Assert(field, check.NotNil)
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.VersionMismatch))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "Version mismatch for field 'field1'. Expected 12345, got 54321.")
	section2 := findSection(config.Sections, "section2")
	c.Assert(section2, check.NotNil)
	c.Assert(section2.ValidationErrors, check.HasLen, 0)
	fields2 := section2.Fields
	c.Assert(fields2, check.HasLen, 2)
	c.Check(fields2[0].ValidationErrors, check.HasLen, 0)
	c.Check(fields2[1].ValidationErrors, check.HasLen, 0)
}

func (s *MergeSuite) TestSectionVersionMismatch(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:     "section1",
				Version: "12345",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
			{
				Key:     "section2",
				Version: "54321",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:     "section1",
				Version: "54321",
				Rename:  "new_section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
			{
				Key:     "section2",
				Version: "54321",
				Rename:  "new_section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
		},
	}

	config, err := MergeUpdate(partialUpdate, config)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	section := findSection(config.Sections, "new_section1")
	c.Assert(section, check.NotNil)
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(section.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.VersionMismatch))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Version mismatch for section 'section1'. Expected 12345, got 54321.")
	section2 := findSection(config.Sections, "new_section2")
	c.Assert(section2, check.NotNil)
	c.Assert(section2.ValidationErrors, check.HasLen, 0)
}

func (s *MergeSuite) TestAddSection(c *check.C) {

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "",
				Rename: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, false)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)

	sectionOne := findSection(config.Sections, "section1")
	c.Assert(sectionOne, check.NotNil)
	c.Assert(sectionOne.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionOne.Fields, check.HasLen, 1)
	c.Check(sectionOne.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionOne.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})

	sectionTwo := findSection(config.Sections, "section2")
	c.Assert(sectionTwo, check.NotNil)
	c.Assert(sectionTwo.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionTwo.Fields, check.HasLen, 1)
	c.Check(sectionTwo.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionTwo.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
}

func (s *MergeSuite) TestRenameSection(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "section1",
				Rename: "section3",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, false)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	sectionOne := findSection(config.Sections, "section3")
	c.Assert(sectionOne, check.NotNil)
	c.Check(sectionOne.oldKey, check.Equals, "section1")
	c.Check(sectionOne.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionOne.Fields, check.HasLen, 1)
	c.Check(sectionOne.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionOne.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "new value"})
	sectionTwo := findSection(config.Sections, "section2")
	c.Assert(sectionTwo, check.NotNil)
	c.Assert(sectionTwo.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionTwo.Fields, check.HasLen, 1)
	c.Check(sectionTwo.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionTwo.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
}

func (s *MergeSuite) TestRenameSectionInvalidKey(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "section1",
				Rename: "section1.invalid",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, true)

	c.Check(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	sectionOne := findSection(config.Sections, "section1.invalid")
	c.Assert(sectionOne, check.NotNil)
	c.Assert(sectionOne.ValidationErrors, check.HasLen, 1)
	c.Check(sectionOne.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(sectionOne.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.InvalidKey))
	c.Check(sectionOne.ValidationErrors[0].Message, check.Equals, "Invalid key.")
}

func (s *MergeSuite) TestNewSectionInvalidKey(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "",
				Rename: "new.invalid",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, true)

	c.Check(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	newSection := findSection(config.Sections, "new.invalid")
	c.Assert(newSection, check.NotNil)
	c.Assert(newSection.ValidationErrors, check.HasLen, 1)
	c.Check(newSection.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(newSection.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.InvalidKey))
	c.Check(newSection.ValidationErrors[0].Message, check.Equals, "Invalid key.")
}

func (s *MergeSuite) TestRemoveSection(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "section2",
				Remove: true,
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, false)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	c.Check(config.Sections[0].Key, check.Equals, "section1")
	sectionOne := config.Sections[0]
	c.Assert(sectionOne.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionOne.Fields, check.HasLen, 1)
	c.Check(sectionOne.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionOne.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
}

func (s *MergeSuite) TestRemoveFieldFromSection(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:    "field1",
						Remove: true,
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, false)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	c.Check(config.Sections[0].Key, check.Equals, "section1")
	sectionOne := config.Sections[0]
	c.Assert(sectionOne.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionOne.Fields, check.HasLen, 1)
	c.Check(sectionOne.Fields[0].Key, check.Equals, "field2")
	c.Check(sectionOne.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
}

func (s *MergeSuite) TestAddSectionsFromNothing(c *check.C) {
	config := &Section{
		Key: "config",
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "",
				Rename: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
			{
				Key:    "",
				Rename: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, false)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)

	sectionOne := findSection(config.Sections, "section1")
	c.Assert(sectionOne, check.NotNil)
	c.Assert(sectionOne.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionOne.Fields, check.HasLen, 1)
	c.Check(sectionOne.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionOne.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	sectionTwo := findSection(config.Sections, "section2")
	c.Assert(sectionTwo, check.NotNil)
	c.Assert(sectionTwo.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionTwo.Fields, check.HasLen, 1)
	c.Check(sectionTwo.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionTwo.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
}

func (s *MergeSuite) TestNoNewSections(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Sections: []*Section{
					{
						Key: "multi-valued section",
						Fields: []*Field{
							{
								Key:        "field1",
								FieldValue: schema.StringValue{Value: "multi1"},
							},
						},
					},
					{
						Key: "multi-valued section 2",
						Fields: []*Field{
							{
								Key:        "field1",
								FieldValue: schema.StringValue{Value: "multi2"},
							},
						},
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, false)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	sectionOne := findSection(config.Sections, "section1")
	c.Assert(sectionOne, check.NotNil)
	c.Assert(sectionOne.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionOne.Sections, check.HasLen, 2)
	multiOneSection := findSection(sectionOne.Sections, "multi-valued section")
	c.Assert(multiOneSection, check.NotNil)
	c.Assert(multiOneSection.ValidationErrors, check.HasLen, 0)
	c.Assert(multiOneSection.Fields, check.HasLen, 1)
	c.Check(multiOneSection.Fields[0].Key, check.Equals, "field1")
	c.Check(multiOneSection.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "multi1"})
	multiTwoSection := findSection(sectionOne.Sections, "multi-valued section 2")
	c.Assert(multiTwoSection, check.NotNil)
	c.Assert(multiTwoSection.ValidationErrors, check.HasLen, 0)
	c.Assert(multiTwoSection.Fields, check.HasLen, 1)
	c.Check(multiTwoSection.Fields[0].Key, check.Equals, "field1")
	c.Check(multiTwoSection.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "multi2"})
	sectionTwo := findSection(config.Sections, "section2")
	c.Assert(sectionTwo, check.NotNil)
	c.Assert(sectionTwo.ValidationErrors, check.HasLen, 0)
	c.Assert(sectionTwo.Fields, check.HasLen, 1)
	c.Check(sectionTwo.Fields[0].Key, check.Equals, "field2")
	c.Check(sectionTwo.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "new value"})
}

func (s *MergeSuite) TestDuplicateSectionKeyInUpdate(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
			{
				Key:    "",
				Rename: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value 2"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, true)

	c.Assert(config.ValidationErrors, check.HasLen, 1)
	c.Check(config.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(config.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.DuplicateKey))
	c.Check(config.ValidationErrors[0].Message, check.Equals, "Duplicate section \"section1\". Section name must be unique. Choose a different name or remove the duplicate section.")
	c.Assert(config.Sections, check.HasLen, 1)
}

func (s *MergeSuite) TestDuplicateSectionKeyInCurrentConfig(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, false)

	// We don't return validation errors from MergeUpdate for duplicates in the
	// current config, we should have warned about it when validating the existing config,
	// and here they'll just be ignored and removed once the save takes place.
	c.Check(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
}

func (s *MergeSuite) TestDuplicateFieldKeyInUpdate(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value 2"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, true)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(section.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.DuplicateKey))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Duplicate field \"field1\". Remove the field to resolve.")
}

func (s *MergeSuite) TestDuplicateFieldKeyInCurrentConfig(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value2"},
					},
				},
			},
		},
	}

	partialUpdate := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value"},
					},
				},
			},
		},
	}

	config, hasValidationErrors := MergeUpdate(partialUpdate, config)
	c.Assert(hasValidationErrors, check.Equals, false)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	// We don't return validation errors from MergeUpdate for duplicates in the
	// current config, we should have warned about it when validating the existing config,
	// and here they'll just be ignored and removed once the save takes place.
	c.Check(section.ValidationErrors, check.HasLen, 0)
}

func TestMerge(t *testing.T) {
	_ = check.Suite(&MergeSuite{})
	check.TestingT(t)
}
