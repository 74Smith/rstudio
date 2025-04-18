/*
 * validate_test.go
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
	"regexp"
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values/validation_errors"
	"gopkg.in/check.v1"
)

type ValidateSuite struct{}

func (s *ValidateSuite) TestConfigSchemaOrdering(c *check.C) {
	// Partial updates can be ordered in any way, but the validated config should always be returned in the order of the schema on sections and fields
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
					{
						Name:         "field2",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
			{
				Name: "section2",
				Key:  "section2",
				Fields: []schema.FieldSchema{
					{
						Name:         "field3",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
					{
						Name:         "field4",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
			{
				Name: "section3",
				Key:  "section3",
				Fields: []schema.FieldSchema{
					{
						Name:         "field5",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section3",
				Fields: []*Field{
					{
						Key:        "field5",
						FieldValue: schema.StringValue{Value: "field5 value"},
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field4",
						FieldValue: schema.StringValue{Value: "field4 value"},
					},
					{
						Key:        "field3",
						FieldValue: schema.StringValue{Value: "field3 value"},
					},
				},
			},
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "field2 value"},
					},
				},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 3)
	c.Check(config.Sections[0].Key, check.Equals, "section1")
	c.Check(config.Sections[1].Key, check.Equals, "section2")
	c.Check(config.Sections[2].Key, check.Equals, "section3")

	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 1)
	c.Check(section.Fields[0].Key, check.Equals, "field2")
	c.Check(section.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "field2 value"})
	section = config.Sections[1]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 2)
	c.Check(section.Fields[0].Key, check.Equals, "field3")
	c.Check(section.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "field3 value"})
	c.Check(section.Fields[1].Key, check.Equals, "field4")
	c.Check(section.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "field4 value"})
	section = config.Sections[2]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 1)
	c.Check(section.Fields[0].Key, check.Equals, "field5")
	c.Check(section.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "field5 value"})
}

func (s *ValidateSuite) TestMissingRequiredFieldInSection(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
						Constraints: schema.RequiredConstraint{
							Required: true,
						},
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "section1",
				Fields: []*Field{},
			},
		},
	}
	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Field 'field1' is required.")
}

func (s *ValidateSuite) TestInvalidFieldType(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "floatField",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
					},
					{
						Name:         "stringField",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
					{
						Name:         "boolField",
						ValueType:    schema.ValueType(schema.BoolType),
						DefaultValue: nil,
					},
					{
						Name:         "stringListField",
						ValueType:    schema.ValueType(schema.StringListType),
						DefaultValue: nil,
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "floatField",
						FieldValue: schema.StringValue{Value: "value1"},
					},
					{
						Key:        "stringField",
						FieldValue: schema.FloatValue{Value: 1.23},
					},
					{
						Key:        "boolField",
						FieldValue: schema.StringValue{Value: "value1"},
					},
					{
						Key:        "stringListField",
						FieldValue: schema.BoolValue{Value: true},
					},
				},
			},
		},
	}
	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 4)
	field := section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"value1\" is invalid. Expected numeric value.")
	field = section.Fields[1]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"1.23\" is invalid. Expected text value.")
	field = section.Fields[2]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "Current value \"value1\" is invalid. Click the toggle to select a valid value.")
	field = section.Fields[3]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"true\" is invalid. Expected text list value.")
}

func (s *ValidateSuite) TestSectionsConstraint(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
						Constraints: schema.SectionsConstraint{
							Key: "config.b1.3",
						},
					},
					{
						Name:         "field2",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
						Constraints: schema.SectionsConstraint{
							Key: "invalid.sections.key",
						},
					},
				},
			},
			{
				Name: "a1",
				Key:  "a1",
				Sections: []schema.SectionSchema{
					{
						Name: "2",
						Key:  "2",
						Sections: []schema.SectionSchema{
							{
								Name:        "3",
								Key:         "",
								MultiValued: true,
							},
						},
					},
				},
			},
			{
				Name: "b1",
				Key:  "b1",
				Sections: []schema.SectionSchema{
					{
						Name: "2",
						Key:  "2",
					},
					{
						Name: "3",
						Key:  "3",
						Sections: []schema.SectionSchema{
							{
								Name:        "Something",
								Key:         "",
								MultiValued: true,
							},
						},
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "a1",
				Sections: []*Section{
					{
						Key:      "2",
						Sections: []*Section{},
					},
				},
			},
			{
				Key: "b1",
				Sections: []*Section{
					{
						Key: "2",
					},
					{
						Key: "3",
						Sections: []*Section{
							{
								Key: "4",
							},
							{
								Key: "5",
							},
						},
					},
				},
			},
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

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 3)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Check(section.Fields, check.HasLen, 2)
	field := section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"value1\" is invalid. Expected one of: \"4\", \"5\".")
	field = section.Fields[1]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "Invalid path for sections constraint: invalid.sections.key")

	config = &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "section3"},
					},
				},
			},
			{
				Key: "b1",
				Sections: []*Section{
					{
						Key: "2",
					},
					{
						Key:      "3",
						Sections: []*Section{},
					},
				},
			},
		},
	}

	config, err = ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	section = config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 1)
	field = section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"section3\" is invalid. Add at least one Something to define a valid option.")
}

func (s *ValidateSuite) TestSectionsConstraintStringList(c *check.C) {
	// should apply the sections constraint to each string in the list
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Fields: []schema.FieldSchema{
			{
				Name:         "field1",
				ValueType:    schema.ValueType(schema.StringListType),
				DefaultValue: nil,
				Constraints: schema.SectionsConstraint{
					Key: "config.section",
				},
			},
		},
		Sections: []schema.SectionSchema{
			{
				Name: "section",
				Key:  "section",
				Sections: []schema.SectionSchema{
					{
						Key: "1",
					},
					{
						Key: "2",
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Fields: []*Field{
			{
				Key:        "field1",
				FieldValue: schema.StringListValue{Value: []string{"1", "2"}},
			},
		},
		Sections: []*Section{
			{
				Key: "section",
				Sections: []*Section{
					{
						Key: "1",
					},
					{
						Key: "2",
					},
				},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Check(err, check.IsNil)

	c.Check(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Fields, check.HasLen, 1)
	field := config.Fields[0]
	c.Check(field.ValidationErrors, check.HasLen, 0)
}

func (s *ValidateSuite) TestListConstraint(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
						Constraints: schema.ListConstraint{
							Values: []string{"value1", "value2"},
						},
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value3"},
					},
				},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 1)
	field := section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"value3\" is invalid. Expected one of: \"value1\", \"value2\".")
}

func (s *ValidateSuite) TestRangeConstraint(c *check.C) {
	min := 0.23
	max := 10.123
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "minField",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
						Constraints: schema.RangeConstraint{
							Min: &min,
						},
					},
					{
						Name:         "maxField",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
						Constraints: schema.RangeConstraint{
							Max: &max,
						},
					},
					{
						Name:         "minMaxField",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
						Constraints: schema.RangeConstraint{
							Min: &min,
							Max: &max,
						},
					},
					{
						Name:         "exclusiveMin",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
						Constraints: schema.RangeConstraint{
							ExclusiveMin: &min,
						},
					},
					{
						Name:         "exclusiveMax",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
						Constraints: schema.RangeConstraint{
							ExclusiveMax: &max,
						},
					},
					{
						Name:         "exclusiveMinMax",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
						Constraints: schema.RangeConstraint{
							ExclusiveMin: &min,
							ExclusiveMax: &max,
						},
					},
					{
						Name:         "inclusiveMinExclusiveMax",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
						Constraints: schema.RangeConstraint{
							Min:          &min,
							ExclusiveMax: &max,
						},
					},
					{
						Name:         "inclusiveMaxExclusiveMin",
						ValueType:    schema.ValueType(schema.FloatType),
						DefaultValue: nil,
						Constraints: schema.RangeConstraint{
							Max:          &max,
							ExclusiveMin: &min,
						},
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "minField",
						FieldValue: schema.FloatValue{Value: -1.23},
					},
					{
						Key:        "maxField",
						FieldValue: schema.FloatValue{Value: 11.23},
					},
					{
						Key:        "minMaxField",
						FieldValue: schema.FloatValue{Value: -1.23},
					},
					{
						Key:        "exclusiveMin",
						FieldValue: schema.FloatValue{Value: 0.23},
					},
					{
						Key:        "exclusiveMax",
						FieldValue: schema.FloatValue{Value: 10.23},
					},
					{
						Key:        "exclusiveMinMax",
						FieldValue: schema.FloatValue{Value: 0.23},
					},
					{
						Key:        "inclusiveMinExclusiveMax",
						FieldValue: schema.FloatValue{Value: -1.23},
					},
					{
						Key:        "inclusiveMaxExclusiveMin",
						FieldValue: schema.FloatValue{Value: 0.23},
					},
				},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 8)
	field := section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"-1.23\" is invalid. Value must be greater than or equal to 0.23.")
	field = section.Fields[1]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"11.23\" is invalid. Value must be less than or equal to 10.123.")
	field = section.Fields[2]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"-1.23\" is invalid. Value must be greater than or equal to 0.23 and less than or equal to 10.123.")
	field = section.Fields[3]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"0.23\" is invalid. Value must be greater than 0.23.")
	field = section.Fields[4]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"10.23\" is invalid. Value must be less than 10.123.")
	field = section.Fields[5]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"0.23\" is invalid. Value must be greater than 0.23 and less than 10.123.")
	field = section.Fields[6]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"-1.23\" is invalid. Value must be greater than or equal to 0.23 and less than 10.123.")
	field = section.Fields[7]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"0.23\" is invalid. Value must be greater than 0.23 and less than or equal to 10.123.")

	// For some fields we need to check the other bound
	config = &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "minMaxField",
						FieldValue: schema.FloatValue{Value: 11.0},
					},
					{
						Key:        "exclusiveMinMax",
						FieldValue: schema.FloatValue{Value: 10.123},
					},
					{
						Key:        "inclusiveMinExclusiveMax",
						FieldValue: schema.FloatValue{Value: 10.123},
					},
					{
						Key:        "inclusiveMaxExclusiveMin",
						FieldValue: schema.FloatValue{Value: 11.0},
					},
				},
			},
		},
	}

	config, err = ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section = config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 4)
	field = section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"11\" is invalid. Value must be greater than or equal to 0.23 and less than or equal to 10.123.")
	field = section.Fields[1]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"10.123\" is invalid. Value must be greater than 0.23 and less than 10.123.")
	field = section.Fields[2]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"10.123\" is invalid. Value must be greater than or equal to 0.23 and less than 10.123.")
	field = section.Fields[3]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"11\" is invalid. Value must be greater than 0.23 and less than or equal to 10.123.")
}

func (s *ValidateSuite) TestPatternConstraint(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
						Constraints: schema.PatternConstraint{
							Pattern: schema.PatternConstraintDefinition{
								Regexp: regexp.MustCompile(`^[a-z]+$`),
								Error:  "lowercase only",
							},
						},
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "123"},
					},
				},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 1)
	field := section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"123\" is invalid. lowercase only")

	config = &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "abc"},
					},
				},
			},
		},
	}

	config, err = ValidateConfig(config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section = config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 1)
	field = section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 0)
}

func (s *ValidateSuite) TestPatternConstraintStringList(c *check.C) {
	// should apply the pattern constraint to each string in the list
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Fields: []schema.FieldSchema{
			{
				Name:         "field1",
				ValueType:    schema.ValueType(schema.StringListType),
				DefaultValue: nil,
				Constraints: schema.PatternConstraint{
					Pattern: schema.PatternConstraintDefinition{
						Regexp: regexp.MustCompile(`^[a-z]+$`),
						Error:  "lowercase only",
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Fields: []*Field{
			{
				Key:        "field1",
				FieldValue: schema.StringListValue{Value: []string{"abc", "def"}},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Fields, check.HasLen, 1)
	field := config.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 0)

	config = &Section{
		Key: "config",
		Fields: []*Field{
			{
				Key:        "field1",
				FieldValue: schema.StringListValue{Value: []string{"123", "def"}},
			},
		},
	}

	config, err = ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Fields, check.HasLen, 1)
	field = config.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"123\" is invalid. lowercase only")
}

func (s *ValidateSuite) TestValidateUpdate(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
		},
	}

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

	data := []byte(`
	{
		"key": "config",
		"sections": [
			{
				"key": "section1",
				"fields": [
					{
						"key": "field1",
						"value": "value2"
					}
				]
			}
		]
	}
	`)
	config, err := ValidateUpdate(data, config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Check(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 1)
	field := section.Fields[0]
	c.Assert(field.ValidationErrors, check.HasLen, 0)
	c.Check(field.FieldValue, check.DeepEquals, schema.StringValue{Value: "value2"})
}

func (s *ValidateSuite) TestValidateUpdateValidationErrors(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
						Constraints: schema.RequiredConstraint{
							Required: true,
						},
					},
				},
			},
			{
				Name: "section2",
				Key:  "section2",
				Sections: []schema.SectionSchema{
					{
						Name:        "Mult-valued Section",
						MultiValued: true,
						Key:         "",
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "section1",
				Fields: []*Field{},
			},
			{
				Key: "section2",
				Sections: []*Section{
					{
						Key:    "",
						Rename: "",
					},
				},
			},
		},
	}

	data := []byte(`
	{
		"key": "config",
		"sections": [
			{
				"key": "section1",
				"fields": []
			},
			{
				"key": "section2",
				"sections": [
					{
						"key": ""
					}
				]
			}
		]
	}
	`)
	config, err := ValidateUpdate(data, config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Check(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Field 'field1' is required.")

	// Section 2
	// This test case covers errors appended during the MergeUpdate step.
	section = config.Sections[1]
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Section name must not be empty.")
}

func (s *ValidateSuite) TestValidateUpdateUnparseableData(c *check.C) {
	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "section1",
				Fields: []*Field{},
			},
		},
	}

	data := []byte("invalid")
	config, err := ValidateUpdate(data, config, &schema.SectionSchema{})
	c.Check(err, check.NotNil)
	c.Check(config, check.IsNil)
}

func (s *ValidateSuite) TestUnexpectedSection(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
		},
	}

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
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Assert(config.ValidationErrors, check.HasLen, 1)
	c.Check(config.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Warning))
	c.Check(config.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.UnrecognizedKey))
	c.Check(config.ValidationErrors[0].Message, check.Equals, "Unrecognized section 'section2'.")
}

func (s *ValidateSuite) TestUnexpectedFieldInSection(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
		},
	}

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

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 1)
	section := config.Sections[0]
	c.Assert(section.Fields, check.HasLen, 1)
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Warning))
	c.Check(section.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.UnrecognizedKey))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Unrecognized field 'field2'.")
}

func (s *ValidateSuite) TestDuplicateSectionKey(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "section1",
				Key:  "section1",
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
		},
	}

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
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Assert(config.ValidationErrors, check.HasLen, 1)
	c.Check(config.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Warning))
	c.Check(config.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.DuplicateKey))
	c.Check(config.ValidationErrors[0].Message, check.Equals, "Current configuration has a duplicate section \"section1\". Duplicate will be removed from the configuration by the next save.")
	c.Assert(config.Sections, check.HasLen, 1)
}

func (s *ValidateSuite) TestDuplicateFieldKey(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Fields: []schema.FieldSchema{
			{
				Name:         "field1",
				ValueType:    schema.ValueType(schema.StringType),
				DefaultValue: nil,
			},
		},
	}

	config := &Section{
		Key: "config",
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
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Assert(config.ValidationErrors, check.HasLen, 1)
	c.Check(config.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Warning))
	c.Check(config.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.DuplicateKey))
	c.Check(config.ValidationErrors[0].Message, check.Equals, "Current configuration has a duplicate field \"field1\". Duplicate will be removed from the configuration by the next save.")
	c.Assert(config.Fields, check.HasLen, 1)
}

func (s *ValidateSuite) TestConstraintInMultiValuedSection(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name:        "section1",
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
						Constraints: schema.RequiredConstraint{
							Required: true,
						},
					},
					{
						Name:         "field2",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
						Constraints: schema.ListConstraint{
							Values: []string{"value1", "value2"},
						},
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "section1",
				Fields: []*Field{},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
					},
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "value3"},
					},
				},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.NotNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(section.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Field 'field1' is required.")
	section = config.Sections[1]
	c.Check(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 2)
	field := section.Fields[0]
	c.Check(field.ValidationErrors, check.HasLen, 0)
	field = section.Fields[1]
	c.Assert(field.ValidationErrors, check.HasLen, 1)
	c.Check(field.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Error))
	c.Check(field.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.Constraint))
	c.Check(field.ValidationErrors[0].Message, check.Equals, "\"value3\" is invalid. Expected one of: \"value1\", \"value2\".")
}

func (s *ValidateSuite) TestUnexpectedFieldInMultiValuedSection(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name:        "section",
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key:    "section2",
				Fields: []*Field{},
			},
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "value1"},
					},
				},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Check(err, check.IsNil)

	c.Assert(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	section = config.Sections[1]
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Warning))
	c.Check(section.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.UnrecognizedKey))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Unrecognized field 'field2'.")
}

func (s *ValidateSuite) TestDuplicateFieldKeyInMultiValuedSection(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name:        "section1",
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:         "field1",
						ValueType:    schema.ValueType(schema.StringType),
						DefaultValue: nil,
					},
				},
			},
		},
	}

	config := &Section{
		Key: "config",
		Sections: []*Section{
			{
				Key: "section2",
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
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value3"},
					},
				},
			},
		},
	}

	config, err := ValidateConfig(config, &testSchema)
	c.Assert(err, check.IsNil)

	c.Check(config.ValidationErrors, check.HasLen, 0)
	c.Assert(config.Sections, check.HasLen, 2)
	section := config.Sections[0]
	c.Assert(section.ValidationErrors, check.HasLen, 1)
	c.Check(section.ValidationErrors[0].Level, check.Equals, validation_errors.ErrorLevel(validation_errors.Warning))
	c.Check(section.ValidationErrors[0].Type, check.Equals, validation_errors.ErrorType(validation_errors.DuplicateKey))
	c.Check(section.ValidationErrors[0].Message, check.Equals, "Current configuration has a duplicate field \"field1\". Duplicate will be removed from the configuration by the next save.")
	section = config.Sections[1]
	c.Assert(section.ValidationErrors, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 1)
	field := section.Fields[0]
	c.Check(field.ValidationErrors, check.HasLen, 0)
}

func TestValidate(t *testing.T) {
	_ = check.Suite(&ValidateSuite{})
	check.TestingT(t)
}
