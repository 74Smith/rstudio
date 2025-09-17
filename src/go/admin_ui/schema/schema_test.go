/*
 * schema_test.go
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

package schema

import (
	"testing"

	"gopkg.in/check.v1"
)

type SchemaSuite struct{}

func (s *SchemaSuite) TestConfigSchemaFromBytes(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName"
	}`
	schema, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Assert(err, check.IsNil)
	c.Check(schema.Name, check.Equals, "Schema Name")
	c.Check(schema.Key, check.Equals, "schemaName")
}

func (s *SchemaSuite) TestConfigSchemaMissingName(c *check.C) {
	schemaJson := `{
		"key": "schemaName"
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaMissingKey(c *check.C) {
	schemaJson := `{
		"name": "Schema Name"
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaInvalidJson(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName"
	`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaInvalidType(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"type": "invalid"
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaSectionMinimal(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName"
			}
		]
	}`
	schema, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Assert(err, check.IsNil)
	c.Check(schema.Name, check.Equals, "Schema Name")
	c.Check(schema.Key, check.Equals, "schemaName")
	c.Check(len(schema.Sections), check.Equals, 1)
	section := schema.Sections[0]
	c.Check(section.Name, check.Equals, "Section Name")
	c.Check(section.Key, check.Equals, "sectionName")
}

func (s *SchemaSuite) TestConfigSchemaSection(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"source": "test.conf",
				"description": "Section Description",
				"docUrl": "https://example.com",
				"docUrlLabel": "Documentation",
				"constraints": {
					"fromSections": "schemaName.sectionName"
				},
				"multiValued": true
			}
		]
	}`
	schema, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Assert(err, check.IsNil)
	c.Check(schema.Name, check.Equals, "Schema Name")
	c.Check(schema.Key, check.Equals, "schemaName")
	c.Check(len(schema.Sections), check.Equals, 1)

	section := schema.Sections[0]
	c.Check(section.Name, check.Equals, "Section Name")
	c.Check(section.Key, check.Equals, "sectionName")
	c.Check(section.Source, check.Equals, "test.conf")
	c.Check(section.Description, check.Equals, "Section Description")
	c.Check(section.DocUrl, check.Equals, "https://example.com")
	c.Check(section.DocUrlLabel, check.Equals, "Documentation")
	sectionConstraint := section.Constraints.(SectionsConstraint)
	c.Check(sectionConstraint.Key, check.Equals, "schemaName.sectionName")
	c.Check(sectionConstraint.IsRequired(), check.Equals, false)
	c.Check(section.MultiValued, check.Equals, true)
}

func (s *SchemaSuite) TestConfigSchemaSectionInvalidAttributes(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"invalid": "invalid"
			}
		]
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaSectionMissingName(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"key": "sectionName"
			}
		]
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestNewConfigSchemaSectionMissingKey(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name"
			}
		]
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestNewConfigSchemaSectionInvalidKey(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"invalid": "invalid"
			}
		]
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestNewConfigSchemaNestedSections(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"description": "Section Description",
				"sections": [
					{
						"name": "Nested Section Name",
						"key": "nestedSectionName",
						"description": "Nested Section Description",
						"multiValued": true,
						"source": "nested.conf"
					}
				]
			}
		]
	}`
	schema, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Assert(err, check.IsNil)
	c.Check(schema.Name, check.Equals, "Schema Name")
	c.Check(schema.Key, check.Equals, "schemaName")
	c.Check(len(schema.Sections), check.Equals, 1)
	section := schema.Sections[0]
	c.Check(section.Name, check.Equals, "Section Name")
	c.Check(section.Key, check.Equals, "sectionName")
	c.Check(section.Description, check.Equals, "Section Description")
	c.Check(len(section.Sections), check.Equals, 1)
	nestedSection := section.Sections[0]
	c.Check(nestedSection.Name, check.Equals, "Nested Section Name")
	c.Check(nestedSection.Key, check.Equals, "nestedSectionName")
	c.Check(nestedSection.Description, check.Equals, "Nested Section Description")
	c.Check(nestedSection.MultiValued, check.Equals, true)
	c.Check(nestedSection.Source, check.Equals, "nested.conf")

}

func (s *SchemaSuite) TestNewConfigSchemaFields(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"description": "Section Description",
				"source": "test.conf",
				"multiValued": true,
				"fields": [
					{
						"name": "test-string-field",
						"description": "Test String Field Description",
						"source": "test.conf",
						"type": "string",
						"default": "default string value"
					},
					{
						"name": "test-bool-field",
						"description": "Test Bool Field Description",
						"source": "test.conf",
						"type": "boolean",
						"default": true
					},
					{
						"name": "test-number-field",
						"description": "Test Number Field Description",
						"type": "float",
						"default": 3.14
					},
					{
						"name": "test-string-list-field",
						"description": "Test String List Field Description",
						"type": "string-list",
						"default": ["string1", "string2"]
					},
					{
						"name": "test-secure-string-field",
						"description": "Test Secure String Field Description",
						"source": "test.conf",
						"type": "string",
						"secure": true,
						"default": "default secure string value"
					}
				]
			},
			{
				"name": "Section 2 Name",
				"key": "section2Name",
				"sections": [
					{
						"name": "Nested Section Name",
						"key": "nestedSectionName",
						"fields": [
							{
								"name": "nested-string-field",
								"description": "Nested String Field Description",
								"type": "string",
								"default": "default nested string value"
							}
						]
					}
				],
				"fields": [
					{
						"name": "section2-string-field",
						"description": "Section 2 String Field Description",
						"type": "string",
						"default": "default section 2 string value"
					},
					{
						"name": "section2-bool-field",
						"description": "Section 2 Bool Field Description",
						"type": "boolean",
						"default": false
					}
				]
			}
		]
	}`
	schema, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Assert(err, check.IsNil)
	c.Check(schema.Name, check.Equals, "Schema Name")
	c.Check(schema.Key, check.Equals, "schemaName")
	c.Check(len(schema.Sections), check.Equals, 2)
	section := schema.Sections[0]
	c.Check(section.Name, check.Equals, "Section Name")
	c.Check(section.Key, check.Equals, "sectionName")
	c.Check(section.Description, check.Equals, "Section Description")
	c.Check(section.Source, check.Equals, "test.conf")
	c.Check(section.MultiValued, check.Equals, true)
	c.Check(len(section.Fields), check.Equals, 5)
	c.Check(section.Fields[0].Name, check.Equals, "test-string-field")
	c.Check(section.Fields[0].Description, check.Equals, "Test String Field Description")
	c.Check(section.Fields[0].Source, check.Equals, "test.conf")
	c.Check(section.Fields[0].ValueType, check.Equals, ValueType(StringType))
	c.Check(section.Fields[0].Secure, check.Equals, false)
	c.Check(section.Fields[0].DefaultValue.(*StringValue).Value, check.Equals, "default string value")
	c.Check(section.Fields[1].Name, check.Equals, "test-bool-field")
	c.Check(section.Fields[1].Description, check.Equals, "Test Bool Field Description")
	c.Check(section.Fields[1].Source, check.Equals, "test.conf")
	c.Check(section.Fields[1].ValueType, check.Equals, ValueType(BoolType))
	c.Check(section.Fields[1].DefaultValue.(*BoolValue).Value, check.Equals, true)
	c.Check(section.Fields[2].Name, check.Equals, "test-number-field")
	c.Check(section.Fields[2].Description, check.Equals, "Test Number Field Description")
	c.Check(section.Fields[2].ValueType, check.Equals, ValueType(FloatType))
	c.Check(section.Fields[2].DefaultValue.(*FloatValue).Value, check.Equals, 3.14)
	c.Check(section.Fields[3].Name, check.Equals, "test-string-list-field")
	c.Check(section.Fields[3].Description, check.Equals, "Test String List Field Description")
	c.Check(section.Fields[3].ValueType, check.Equals, ValueType(StringListType))
	c.Check(section.Fields[3].DefaultValue.(*StringListValue).Value, check.DeepEquals, []string{"string1", "string2"})
	c.Check(section.Fields[4].Name, check.Equals, "test-secure-string-field")
	c.Check(section.Fields[4].Description, check.Equals, "Test Secure String Field Description")
	c.Check(section.Fields[4].Source, check.Equals, "test.conf")
	c.Check(section.Fields[4].ValueType, check.Equals, ValueType(StringType))
	c.Check(section.Fields[4].Secure, check.Equals, true)
	c.Check(section.Fields[4].DefaultValue.(*StringValue).Value, check.Equals, "default secure string value")
	c.Check(len(schema.Sections[1].Sections), check.Equals, 1)
	sectionTwo := schema.Sections[1]
	c.Check(sectionTwo.Name, check.Equals, "Section 2 Name")
	c.Check(sectionTwo.Key, check.Equals, "section2Name")
	c.Check(len(sectionTwo.Sections), check.Equals, 1)
	nestedSection := sectionTwo.Sections[0]
	c.Check(nestedSection.Name, check.Equals, "Nested Section Name")
	c.Check(nestedSection.Key, check.Equals, "nestedSectionName")
	c.Check(len(nestedSection.Fields), check.Equals, 1)
	c.Check(nestedSection.Fields[0].Name, check.Equals, "nested-string-field")
	c.Check(nestedSection.Fields[0].Description, check.Equals, "Nested String Field Description")
	c.Check(nestedSection.Fields[0].ValueType, check.Equals, ValueType(StringType))
	c.Check(nestedSection.Fields[0].DefaultValue.(*StringValue).Value, check.Equals, "default nested string value")
	c.Check(len(sectionTwo.Fields), check.Equals, 2)
	c.Check(sectionTwo.Fields[0].Name, check.Equals, "section2-string-field")
	c.Check(sectionTwo.Fields[0].Description, check.Equals, "Section 2 String Field Description")
	c.Check(sectionTwo.Fields[0].ValueType, check.Equals, ValueType(StringType))
	c.Check(sectionTwo.Fields[0].DefaultValue.(*StringValue).Value, check.Equals, "default section 2 string value")
	c.Check(sectionTwo.Fields[1].Name, check.Equals, "section2-bool-field")
	c.Check(sectionTwo.Fields[1].Description, check.Equals, "Section 2 Bool Field Description")
	c.Check(sectionTwo.Fields[1].ValueType, check.Equals, ValueType(BoolType))
	c.Check(sectionTwo.Fields[1].DefaultValue.(*BoolValue).Value, check.Equals, false)
}

func (s *SchemaSuite) TestConfigSchemaFieldInvalidType(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"fields": [
					{
						"name": "test-field",
						"type": "invalid"
					}
				]
			}
		]
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaFieldMissingName(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"fields": [
					{
						"type": "string"
					}
				]
			}
		]
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaFieldInvalidAttributes(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"fields": [
					{
						"name": "test-field",
						"invalid": "invalid"
					}
				]
			}
		]
	}`
	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Check(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaConstraints(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"fields": [
					{
						"name": "required-field",
						"description": "Required Field Description",
						"type": "string",
						"constraints": {
							"required": true
						},
						"default": "default value"
					},
					{
						"name": "uri-field",
						"description": "URI Field Description",
						"type": "string",
						"constraints": {
							"fromUri": "/test/uri",
							"required": true
						},
						"default": "default uri value"
					},
					{
						"name": "section-field",
						"description": "Key Field Description",
						"type": "string",
						"constraints": {
							"fromSections": "schemaName.sectionName"
						},
						"default": "default section value"
					},
					{
						"name": "enum-field",
						"description": "Enum Field Description",
						"type": "string",
						"constraints": {
							"inList": ["value1", "value2"]
						},
						"default": "value1"
					},
					{
						"name": "min-field",
						"description": "Min Field Description",
						"type": "float",
						"constraints": {
							"minimum": 0.0
						},
						"default": 0.0
					},
					{
						"name": "max-field",
						"description": "Max Field Description",
						"type": "float",
						"constraints": {
							"maximum": 100.0
						},
						"default": 100.0
					},
					{
						"name": "min-max-field",
						"description": "Min Max Field Description",
						"type": "float",
						"constraints": {
							"minimum": 0.0,
							"maximum": 100.0
						},
						"default": 50.0
					},
					{
						"name": "min-max-field-exclusive",
						"description": "Min Max Field Exclusive Description",
						"type": "float",
						"constraints": {
							"exclusiveMinimum": 0.0,
							"exclusiveMaximum": 100.0
						},
						"default": 50.0
					},
					{
						"name": "pattern-field",
						"description": "Regexp Pattern Field Description",
						"type": "string",
						"constraints": {
							"pattern": {
								"regexp": "^ab*c$",
								"error": "Must be ab*c"
							}
						},
						"default": "abbbc"
					}
				]
			}
		]
	}`
	schema, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Assert(err, check.IsNil)
	c.Check(schema.Name, check.Equals, "Schema Name")
	c.Check(schema.Key, check.Equals, "schemaName")
	c.Check(len(schema.Sections), check.Equals, 1)

	section := schema.Sections[0]
	c.Check(section.Name, check.Equals, "Section Name")
	c.Check(section.Key, check.Equals, "sectionName")
	c.Check(len(section.Fields), check.Equals, 9)

	fields := section.Fields
	c.Check(fields[0].Name, check.Equals, "required-field")
	c.Check(fields[0].Constraints, check.NotNil)
	c.Check(fields[0].Constraints.GetType(), check.Equals, RequiredConstraintType)
	requiredConstraint := fields[0].Constraints.(RequiredConstraint)
	c.Check(requiredConstraint.IsRequired(), check.Equals, true)

	c.Check(fields[1].Name, check.Equals, "uri-field")
	c.Check(fields[1].Constraints, check.NotNil)
	c.Check(fields[1].Constraints.GetType(), check.Equals, UriConstraintType)
	uriConstraint := fields[1].Constraints.(UriConstraint)
	c.Check(uriConstraint.Uri, check.Equals, "/test/uri")
	c.Check(uriConstraint.IsRequired(), check.Equals, true)

	c.Check(fields[2].Name, check.Equals, "section-field")
	c.Check(fields[2].Constraints, check.NotNil)
	c.Check(fields[2].Constraints.GetType(), check.Equals, SectionsConstraintType)
	sectionConstraint := fields[2].Constraints.(SectionsConstraint)
	c.Check(sectionConstraint.Key, check.Equals, "schemaName.sectionName")

	c.Check(fields[3].Name, check.Equals, "enum-field")
	c.Check(fields[3].Constraints, check.NotNil)
	c.Check(fields[3].Constraints.GetType(), check.Equals, ListConstraintType)
	enumConstraint := fields[3].Constraints.(ListConstraint)
	c.Check(enumConstraint.Values, check.DeepEquals, []string{"value1", "value2"})
	c.Check(fields[3].DefaultValue.(*StringValue).Value, check.Equals, "value1")

	c.Check(fields[4].Name, check.Equals, "min-field")
	c.Check(fields[4].Constraints, check.NotNil)
	c.Check(fields[4].Constraints.GetType(), check.Equals, RangeConstraintType)
	minConstraint := fields[4].Constraints.(RangeConstraint)
	c.Check(minConstraint.Min, check.NotNil)
	c.Check(*minConstraint.Min, check.Equals, 0.0)
	c.Check(minConstraint.Max, check.IsNil)
	c.Check(minConstraint.ExclusiveMin, check.IsNil)
	c.Check(minConstraint.ExclusiveMax, check.IsNil)
	c.Check(fields[4].DefaultValue.(*FloatValue).Value, check.Equals, 0.0)

	c.Check(fields[5].Name, check.Equals, "max-field")
	c.Check(fields[5].Constraints, check.NotNil)
	c.Check(fields[5].Constraints.GetType(), check.Equals, RangeConstraintType)
	maxConstraint := fields[5].Constraints.(RangeConstraint)
	c.Check(maxConstraint.Min, check.IsNil)
	c.Check(maxConstraint.Max, check.NotNil)
	c.Check(*maxConstraint.Max, check.Equals, 100.0)
	c.Check(maxConstraint.ExclusiveMin, check.IsNil)
	c.Check(maxConstraint.ExclusiveMax, check.IsNil)
	c.Check(fields[5].DefaultValue.(*FloatValue).Value, check.Equals, 100.0)

	c.Check(fields[6].Name, check.Equals, "min-max-field")
	c.Check(fields[6].Constraints, check.NotNil)
	c.Check(fields[6].Constraints.GetType(), check.Equals, RangeConstraintType)
	minMaxConstraint := fields[6].Constraints.(RangeConstraint)
	c.Check(minMaxConstraint.Min, check.NotNil)
	c.Check(*minMaxConstraint.Min, check.Equals, 0.0)
	c.Check(minMaxConstraint.Max, check.NotNil)
	c.Check(*minMaxConstraint.Max, check.Equals, 100.0)
	c.Check(minMaxConstraint.ExclusiveMin, check.IsNil)
	c.Check(minMaxConstraint.ExclusiveMax, check.IsNil)
	c.Check(fields[6].DefaultValue.(*FloatValue).Value, check.Equals, 50.0)

	c.Check(fields[7].Name, check.Equals, "min-max-field-exclusive")
	c.Check(fields[7].Constraints, check.NotNil)
	c.Check(fields[7].Constraints.GetType(), check.Equals, RangeConstraintType)
	minMaxExclusiveConstraint := fields[7].Constraints.(RangeConstraint)
	c.Check(minMaxExclusiveConstraint.Min, check.IsNil)
	c.Check(minMaxExclusiveConstraint.Max, check.IsNil)
	c.Check(minMaxExclusiveConstraint.ExclusiveMin, check.NotNil)
	c.Check(*minMaxExclusiveConstraint.ExclusiveMin, check.Equals, 0.0)
	c.Check(minMaxExclusiveConstraint.ExclusiveMax, check.NotNil)
	c.Check(*minMaxExclusiveConstraint.ExclusiveMax, check.Equals, 100.0)
	c.Check(fields[7].DefaultValue.(*FloatValue).Value, check.Equals, 50.0)

	c.Check(fields[8].Name, check.Equals, "pattern-field")
	c.Check(fields[8].Constraints, check.NotNil)
	c.Check(fields[8].Constraints.GetType(), check.Equals, PatternConstraintType)
	patternConstraint := fields[8].Constraints.(PatternConstraint)
	c.Check(patternConstraint.Pattern, check.NotNil)
	c.Check(patternConstraint.Pattern.Regexp, check.NotNil)
	patternDefault := fields[8].DefaultValue.(*StringValue).Value
	c.Check(patternDefault, check.Equals, "abbbc")
	match := patternConstraint.Pattern.Regexp.MatchString(patternDefault)
	c.Check(match, check.Equals, true)
	c.Check(patternConstraint.Pattern.Error, check.NotNil)
	c.Check(patternConstraint.Pattern.Error, check.Equals, "Must be ab*c")
}

func (s *SchemaSuite) TestConfigSchemaInvalidPatternConstraint(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"fields": [
					{
						"name": "test-field",
						"description": "Test Field Description",
						"type": "string",
						"constraints": {
							"pattern": "["
						},
						"default": null
					}
				]
			}
		]
	}`

	_, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Assert(err, check.NotNil)
}

func (s *SchemaSuite) TestConfigSchemaFieldNullDefault(c *check.C) {
	schemaJson := `{
		"name": "Schema Name",
		"key": "schemaName",
		"sections": [
			{
				"name": "Section Name",
				"key": "sectionName",
				"fields": [
					{
						"name": "test-field",
						"description": "Test Field Description",
						"type": "string",
						"default": null
					}
				]
			}
		]
	}`

	schema, err := NewConfigSchemaFromBytes([]byte(schemaJson))
	c.Assert(err, check.IsNil)
	c.Check(schema.Name, check.Equals, "Schema Name")
	c.Check(schema.Key, check.Equals, "schemaName")
	c.Check(len(schema.Sections), check.Equals, 1)

	section := schema.Sections[0]
	c.Check(section.Name, check.Equals, "Section Name")
	c.Check(section.Key, check.Equals, "sectionName")
	c.Check(len(section.Fields), check.Equals, 1)

	fields := section.Fields
	c.Check(fields[0].Name, check.Equals, "test-field")
	c.Check(fields[0].Description, check.Equals, "Test Field Description")
	c.Check(fields[0].DefaultValue, check.IsNil)
}

func (s *SchemaSuite) TestConfigSchemaIsValid(c *check.C) {
	// This will panic if the schema has any errors.
	_ = GetConfigSchema()
}

func TestSchema(t *testing.T) {
	_ = check.Suite(&SchemaSuite{})
	check.TestingT(t)
}
