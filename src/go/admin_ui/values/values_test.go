/*
 * values_test.go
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
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"gopkg.in/check.v1"
)

type ValuesSuite struct{}

func (s *ValuesSuite) TestUnmarshalJSON(c *check.C) {
	data := []byte(`{
		"key": "config",
		"sections": [
			{
				"key": "section1",
				"fields": [
					{
						"key": "string-field",
						"version": "12345",
						"value": "value2"
					},
					{
						"key": "value-field",
						"version": "12345",
						"value": false
					},
					{
						"key": "float-field",
						"version": "12345",
						"value": 6.28
					},
					{
						"key": "string-list-field",
						"version": "12345",
						"value": ["value3", "value4"]
					}
				],
				"sections": [
					{
						"key": "section2",
						"sections": [
							{
								"key": "section4",
								"fields": [
									{
										"key": "string-field",
										"version": "12345",
										"value": "value2"
									}
								]
							},
							{
								"key": "section4",
								"fields": [
									{
										"key": "string-field",
										"version": "12345",
										"value": "value3"
									}
								]
							}
						]
					}
				]
			}
		]
	}`)
	var config Section
	err := json.Unmarshal(data, &config)
	c.Assert(err, check.IsNil)

	c.Assert(config.Key, check.Equals, "config")
	c.Assert(config.Sections, check.HasLen, 1)
	section1 := config.Sections[0]
	c.Assert(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 4)
	c.Assert(section1.Fields[0].Key, check.Equals, "string-field")
	c.Assert(section1.Fields[0].Version, check.Equals, "12345")
	c.Assert(section1.Fields[0].FieldValue, check.DeepEquals, schema.StringValue{Value: "value2"})
	c.Assert(section1.Fields[1].Key, check.Equals, "value-field")
	c.Assert(section1.Fields[1].Version, check.Equals, "12345")
	c.Assert(section1.Fields[1].FieldValue, check.DeepEquals, schema.BoolValue{Value: false})
	c.Assert(section1.Fields[2].Key, check.Equals, "float-field")
	c.Assert(section1.Fields[2].Version, check.Equals, "12345")
	c.Assert(section1.Fields[2].FieldValue, check.DeepEquals, schema.FloatValue{Value: 6.28})
	c.Assert(section1.Fields[3].Key, check.Equals, "string-list-field")
	c.Assert(section1.Fields[3].Version, check.Equals, "12345")
	c.Assert(section1.Fields[3].FieldValue, check.DeepEquals, schema.StringListValue{Value: []string{"value3", "value4"}})
	c.Assert(section1.Sections, check.HasLen, 1)
	section2 := section1.Sections[0]
	c.Assert(section2.Key, check.Equals, "section2")
	c.Assert(section2.Sections, check.HasLen, 2)
	section4 := section2.Sections[0]
	c.Assert(section4.Key, check.Equals, "section4")
	c.Assert(section4.Fields, check.HasLen, 1)
	c.Assert(section4.Fields[0].Key, check.Equals, "string-field")
	c.Assert(section4.Fields[0].Version, check.Equals, "12345")
	c.Assert(section4.Fields[0].FieldValue, check.DeepEquals, schema.StringValue{Value: "value2"})
	section4 = section2.Sections[1]
	c.Assert(section4.Key, check.Equals, "section4")
	c.Assert(section4.Fields, check.HasLen, 1)
	c.Assert(section4.Fields[0].Key, check.Equals, "string-field")
	c.Assert(section4.Fields[0].Version, check.Equals, "12345")
	c.Assert(section4.Fields[0].FieldValue, check.DeepEquals, schema.StringValue{Value: "value3"})
}

func (s *ValuesSuite) TestUnmarshalJSONUnparseableValue(c *check.C) {
	data := []byte(`{
		"key": "config",
		"sections": [
			{
				"key": "section1",
				"fields":
					{
						"key": "string-field",
						"version": "12345",
						"value": "value2"
					},
			}
		]
	}`)
	var config Section
	err := json.Unmarshal(data, &config)
	c.Assert(err, check.NotNil)
}

func (s *ValuesSuite) TestMarshalJSON(c *check.C) {
	config := Section{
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
				Sections: []*Section{
					{
						Key: "section2",
						Fields: []*Field{
							{
								Key:        "field2",
								Version:    "12345",
								FieldValue: schema.BoolValue{Value: true},
							},
							{
								Key:        "field3",
								Version:    "12345",
								FieldValue: schema.FloatValue{Value: 3.14},
							},
							{
								Key:        "field4",
								Version:    "12345",
								FieldValue: schema.StringListValue{Value: []string{"value1", "value2"}},
							},
						},
					},
				},
			},
		},
	}
	data, err := json.Marshal(config)
	c.Assert(err, check.IsNil)

	expected := []byte(`{
		"key": "config",
		"sections": [
			{
				"key": "section1",
				"fields": [
					{
						"key": "field1",
						"version": "12345",
						"value": "value1"
					}
				],
				"sections": [
					{
						"key": "section2",
						"fields": [
							{
								"key": "field2",
								"version": "12345",
								"value": true
							},
							{
								"key": "field3",
								"version": "12345",
								"value": 3.14
							},
							{
								"key": "field4",
								"version": "12345",
								"value": ["value1", "value2"]
							}
						]
					}
				]
			}
		]
	}`)
	eMap := make(map[string]any)
	c.Assert(json.Unmarshal(expected, &eMap), check.IsNil)
	aMap := make(map[string]any)
	c.Assert(json.Unmarshal(data, &aMap), check.IsNil)
	c.Assert(aMap, check.DeepEquals, eMap)
}

type MockSourceStore struct {
	expectedSource string
	unprocessed    []UnprocessedSection
}

func (m *MockSourceStore) LoadFromSource(section *Section, sectionSchema *schema.SectionSchema) ([]UnprocessedSection, error) {
	section.Key = sectionSchema.Key
	for _, field := range sectionSchema.Fields {
		section.Fields = append(section.Fields, &Field{
			Key:        field.Name,
			Version:    m.expectedSource,
			FieldValue: field.DefaultValue,
		})
	}
	for _, sec := range sectionSchema.Sections {
		if sec.Source != "" {
			stub := &Section{}
			section.Sections = append(section.Sections, stub)
			m.unprocessed = append(m.unprocessed, UnprocessedSection{
				Schema:  &sec,
				Section: stub,
			})
			continue
		}
		childSection := &Section{
			Key: sec.Key,
		}
		m.LoadFromSource(childSection, &sec)
		section.Sections = append(section.Sections, childSection)
	}
	return m.unprocessed, nil
}

func (m *MockSourceStore) SaveToSource(section *Section, sectionSchema *schema.SectionSchema) error {
	// Set the version of each field to the source
	for _, field := range section.Fields {
		field.Version = m.expectedSource
	}
	for _, sec := range section.Sections {
		m.SaveToSource(sec, nil)
	}
	return nil
}

type MockStoreFactory struct{}

func (m *MockStoreFactory) NewStore(source string) (Store, error) {
	switch source {
	case "source1":
		return &MockSourceStore{expectedSource: source}, nil
	case "source2":
		return &MockSourceStore{expectedSource: source}, nil
	case "source3":
		return &MockSourceStore{expectedSource: source}, nil
	default:
		return nil, fmt.Errorf("unknown source: %s", source)
	}
}

func (s *ValuesSuite) TestNewConfig(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "rootSection",
				Key:  "rootSection",
				Sections: []schema.SectionSchema{
					{
						Name:   "section1",
						Key:    "section1",
						Source: "source1",
						Fields: []schema.FieldSchema{
							{
								Name:         "field1",
								ValueType:    schema.ValueType(schema.StringType),
								DefaultValue: schema.StringValue{Value: "value1"},
							},
						},
						Sections: []schema.SectionSchema{
							{
								Name: "section0",
								Key:  "section0",
								Sections: []schema.SectionSchema{
									{
										Name:   "section2",
										Key:    "section2",
										Source: "source2",
										Fields: []schema.FieldSchema{
											{
												Name:         "field2",
												ValueType:    schema.ValueType(schema.BoolType),
												DefaultValue: schema.BoolValue{Value: true},
											},
											{
												Name:         "field3",
												ValueType:    schema.ValueType(schema.FloatType),
												DefaultValue: schema.FloatValue{Value: 3.14},
											},
										},
									},
								},
							},
						},
					},
					{
						Name:   "section3",
						Key:    "section3",
						Source: "source3",
						Fields: []schema.FieldSchema{
							{
								Name:         "field4",
								ValueType:    schema.ValueType(schema.StringListType),
								DefaultValue: schema.StringListValue{Value: []string{"value1", "value2"}},
							},
						},
					},
				},
			},
		},
	}

	config, err := NewConfig(&testSchema, &MockStoreFactory{})

	c.Assert(err, check.IsNil)
	c.Assert(config, check.NotNil)
	configSection := config.RootSection
	c.Assert(configSection.Key, check.Equals, "config")
	c.Assert(configSection.Sections, check.HasLen, 1)
	rootSection := configSection.Sections[0]
	c.Assert(rootSection.Key, check.Equals, "rootSection")
	c.Assert(rootSection.Sections, check.HasLen, 2)
	sectionOne := rootSection.Sections[0]
	c.Assert(sectionOne.Key, check.Equals, "section1")
	c.Assert(sectionOne.Fields, check.HasLen, 1)
	c.Assert(sectionOne.Fields[0].Key, check.Equals, "field1")
	c.Assert(sectionOne.Fields[0].Version, check.Equals, "source1")
	c.Assert(sectionOne.Fields[0].FieldValue, check.DeepEquals, schema.StringValue{Value: "value1"})
	c.Assert(sectionOne.Sections, check.HasLen, 1)
	sectionZero := sectionOne.Sections[0]
	c.Assert(sectionZero.Key, check.Equals, "section0")
	c.Assert(sectionZero.Sections, check.HasLen, 1)
	sectionTwo := sectionZero.Sections[0]
	c.Assert(sectionTwo.Key, check.Equals, "section2")
	c.Assert(sectionTwo.Fields, check.HasLen, 2)
	c.Assert(sectionTwo.Fields[0].Key, check.Equals, "field2")
	c.Assert(sectionTwo.Fields[0].Version, check.Equals, "source2")
	c.Assert(sectionTwo.Fields[0].FieldValue, check.DeepEquals, schema.BoolValue{Value: true})
	c.Assert(sectionTwo.Fields[1].Key, check.Equals, "field3")
	c.Assert(sectionTwo.Fields[1].Version, check.Equals, "source2")
	c.Assert(sectionTwo.Fields[1].FieldValue, check.DeepEquals, schema.FloatValue{Value: 3.14})
	c.Assert(sectionTwo.Sections, check.HasLen, 0)
	sectionThree := rootSection.Sections[1]
	c.Assert(sectionThree.Key, check.Equals, "section3")
	c.Assert(sectionThree.Fields, check.HasLen, 1)
	c.Assert(sectionThree.Fields[0].Key, check.Equals, "field4")
	c.Assert(sectionThree.Fields[0].Version, check.Equals, "source3")
	c.Assert(sectionThree.Fields[0].FieldValue, check.DeepEquals, schema.StringListValue{Value: []string{"value1", "value2"}})
	c.Assert(sectionThree.Sections, check.HasLen, 0)
}

func (s *ValuesSuite) TestSaveToSource(c *check.C) {
	testSchema := schema.SectionSchema{
		Name: "config",
		Key:  "config",
		Sections: []schema.SectionSchema{
			{
				Name: "rootSection",
				Key:  "rootSection",
				Sections: []schema.SectionSchema{
					{
						Name:   "section1",
						Key:    "section1",
						Source: "source1",
						Fields: []schema.FieldSchema{
							{
								Name:         "field1",
								ValueType:    schema.ValueType(schema.StringType),
								DefaultValue: schema.StringValue{Value: "value1"},
							},
						},
						Sections: []schema.SectionSchema{
							{
								Name: "section0",
								Key:  "section0",
								Sections: []schema.SectionSchema{
									{
										Name:   "section2",
										Key:    "section2",
										Source: "source2",
										Fields: []schema.FieldSchema{
											{
												Name:         "field2",
												ValueType:    schema.ValueType(schema.BoolType),
												DefaultValue: schema.BoolValue{Value: true},
											},
											{
												Name:         "field3",
												ValueType:    schema.ValueType(schema.FloatType),
												DefaultValue: schema.FloatValue{Value: 3.14},
											},
										},
									},
								},
							},
						},
					},
					{
						Name:   "section3",
						Key:    "section3",
						Source: "source3",
						Fields: []schema.FieldSchema{
							{
								Name:         "field4",
								ValueType:    schema.ValueType(schema.StringListType),
								DefaultValue: schema.StringListValue{Value: []string{"value1", "value2"}},
							},
						},
					},
				},
			},
		},
	}

	config, err := NewConfig(&testSchema, &MockStoreFactory{})
	c.Assert(err, check.IsNil)

	err = config.SaveSections(&testSchema)
	c.Assert(err, check.IsNil)

	c.Check(config.RootSection.Key, check.Equals, "config")
	c.Assert(config.RootSection.Sections, check.HasLen, 1)
	rootSection := config.RootSection.Sections[0]
	c.Check(rootSection.Key, check.Equals, "rootSection")
	c.Assert(rootSection.Sections, check.HasLen, 2)
	sectionOne := rootSection.Sections[0]
	c.Check(sectionOne.Key, check.Equals, "section1")
	c.Assert(sectionOne.Fields, check.HasLen, 1)
	c.Check(sectionOne.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionOne.Fields[0].Version, check.Equals, "source1")
	c.Check(sectionOne.Fields[0].FieldValue, check.DeepEquals, schema.StringValue{Value: "value1"})
	c.Assert(sectionOne.Sections, check.HasLen, 1)
	sectionZero := sectionOne.Sections[0]
	c.Check(sectionZero.Key, check.Equals, "section0")
	c.Assert(sectionZero.Sections, check.HasLen, 1)
	sectionTwo := sectionZero.Sections[0]
	c.Check(sectionTwo.Key, check.Equals, "section2")
	c.Assert(sectionTwo.Fields, check.HasLen, 2)
	c.Check(sectionTwo.Fields[0].Key, check.Equals, "field2")
	c.Check(sectionTwo.Fields[0].Version, check.Equals, "source2")
	c.Check(sectionTwo.Fields[0].FieldValue, check.DeepEquals, schema.BoolValue{Value: true})
	c.Check(sectionTwo.Fields[1].Key, check.Equals, "field3")
	c.Check(sectionTwo.Fields[1].Version, check.Equals, "source2")
	c.Check(sectionTwo.Fields[1].FieldValue, check.DeepEquals, schema.FloatValue{Value: 3.14})
	c.Check(sectionTwo.Sections, check.HasLen, 0)
	sectionThree := rootSection.Sections[1]
	c.Check(sectionThree.Key, check.Equals, "section3")
	c.Assert(sectionThree.Fields, check.HasLen, 1)
	c.Check(sectionThree.Fields[0].Key, check.Equals, "field4")
	c.Check(sectionThree.Fields[0].Version, check.Equals, "source3")
	c.Check(sectionThree.Fields[0].FieldValue, check.DeepEquals, schema.StringListValue{Value: []string{"value1", "value2"}})
	c.Check(sectionThree.Sections, check.HasLen, 0)
}

func TestValues(t *testing.T) {
	_ = check.Suite(&ValuesSuite{})
	check.TestingT(t)
}
