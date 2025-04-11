/*
 * ini_test.go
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
	"os"
	"os/exec"
	"path/filepath"
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"gopkg.in/check.v1"
)

type IniSuite struct{}

type MockPathResolver struct {
	path string
}

func (m *MockPathResolver) ResolveExisting(path string) string {
	return m.path
}

func (m *MockPathResolver) ResolvePath(path string) string {
	return m.path
}

func (s *IniSuite) TestLoadFromSource(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
root=value
[section1]
field1=value1
field2=value2
[section1.2]
field3=value3
[section1.3]
field3=value3
[section2]
field5=value5
[section2.nested]
field6=value6
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Fields: []schema.FieldSchema{
			{
				Name:      "root",
				ValueType: schema.StringType,
			},
		},
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
				Sections: []schema.SectionSchema{
					{
						Key:         "",
						MultiValued: true,
						Fields: []schema.FieldSchema{
							{
								Name:      "field3",
								ValueType: schema.StringType,
							},
						},
					},
				},
			},
			{
				Key: "section2",
				Fields: []schema.FieldSchema{
					{
						Name:      "field5",
						ValueType: schema.StringType,
					},
				},
				Sections: []schema.SectionSchema{
					{
						Key: "nested",
						Fields: []schema.FieldSchema{
							{
								Name:      "field6",
								ValueType: schema.StringType,
							},
						},
					},
				},
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 1)
	c.Check(section.Fields[0].Key, check.Equals, "root")
	c.Check(section.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value"})
	c.Assert(section.Sections, check.HasLen, 2)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field2")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
	c.Assert(section1.Sections, check.HasLen, 2)
	section1_2 := section1.Sections[0]
	c.Check(section1_2.Key, check.Equals, "2")
	c.Assert(section1_2.Fields, check.HasLen, 1)
	c.Check(section1_2.Fields[0].Key, check.Equals, "field3")
	c.Check(section1_2.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value3"})
	section1_3 := section1.Sections[1]
	c.Check(section1_3.Key, check.Equals, "3")
	c.Assert(section1_3.Fields, check.HasLen, 1)
	c.Check(section1_3.Fields[0].Key, check.Equals, "field3")
	c.Check(section1_3.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value3"})
	section2 := section.Sections[1]
	c.Check(section2.Key, check.Equals, "section2")
	c.Check(section2.Fields, check.HasLen, 1)
	c.Check(section2.Fields[0].Key, check.Equals, "field5")
	c.Check(section2.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value5"})
	c.Assert(section2.Sections, check.HasLen, 1)
	section2Nested := section2.Sections[0]
	c.Check(section2Nested.Key, check.Equals, "nested")
	c.Assert(section2Nested.Fields, check.HasLen, 1)
	c.Check(section2Nested.Fields[0].Key, check.Equals, "field6")
	c.Check(section2Nested.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value6"})
}

func (s *IniSuite) TestSectionNotPresent(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Fields: []schema.FieldSchema{
			{
				Name:      "root",
				ValueType: schema.StringType,
			},
		},
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
				Sections: []schema.SectionSchema{
					{
						Key: "section2",
						Fields: []schema.FieldSchema{
							{
								Name:      "field3",
								ValueType: schema.StringType,
							},
						},
					},
				},
			},
			{
				Key: "section3",
				Fields: []schema.FieldSchema{
					{
						Name:      "field4",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 1)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field2")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
	c.Assert(section1.Sections, check.HasLen, 0)
}

func (s *IniSuite) TestRootMultiValued(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=1.0
[section2]
field1=value1
field2=1.0
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.FloatType,
					},
				},
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 2)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field2")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.FloatValue{Value: 1.0})
	section2 := section.Sections[1]
	c.Check(section2.Key, check.Equals, "section2")
	c.Assert(section2.Fields, check.HasLen, 2)
	c.Check(section2.Fields[0].Key, check.Equals, "field1")
	c.Check(section2.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section2.Fields[1].Key, check.Equals, "field2")
	c.Check(section2.Fields[1].FieldValue, check.Equals, schema.FloatValue{Value: 1.0})
}

func (s *IniSuite) TestLoadDuplicateSections(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2
[section1]
field1=value3
field2=value4
`)

	c.Assert(err, check.IsNil)
	f.Close()
	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}
	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	c.Check(unprocessed, check.HasLen, 0)
	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 2)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field2")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
	section2 := section.Sections[1]
	c.Check(section2.Key, check.Equals, "section1")
	c.Assert(section2.Fields, check.HasLen, 2)
	c.Check(section2.Fields[0].Key, check.Equals, "field1")
	c.Check(section2.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value3"})
	c.Check(section2.Fields[1].Key, check.Equals, "field2")
	c.Check(section2.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value4"})
}

func (s *IniSuite) TestLoadDuplicationMultiValued(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2
[section1]
field1=value3
field2=value4
`)
	c.Assert(err, check.IsNil)
	f.Close()
	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}
	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}
	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)
	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 2)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field2")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
	section2 := section.Sections[1]
	c.Check(section2.Key, check.Equals, "section1")
	c.Assert(section2.Fields, check.HasLen, 2)
	c.Check(section2.Fields[0].Key, check.Equals, "field1")
	c.Check(section2.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value3"})
	c.Check(section2.Fields[1].Key, check.Equals, "field2")
	c.Check(section2.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value4"})
}

func (s *IniSuite) TestLoadDuplicateKeys(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field1=value2
`)
	c.Assert(err, check.IsNil)
	f.Close()
	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}
	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}
	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)
	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 1)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field1")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
}

func (s *IniSuite) TestValueParsing(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
string=value
int=1
float=1.1
bool=1
stringArray=value1,value2
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Fields: []schema.FieldSchema{
			{
				Name:      "string",
				ValueType: schema.StringType,
			},
			{
				Name:      "int",
				ValueType: schema.FloatType,
			},
			{
				Name:      "float",
				ValueType: schema.FloatType,
			},
			{
				Name:      "bool",
				ValueType: schema.BoolType,
			},
			{
				Name:      "stringArray",
				ValueType: schema.StringListType,
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 5)
	c.Check(section.Fields[0].Key, check.Equals, "string")
	c.Check(section.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value"})
	c.Check(section.Fields[1].Key, check.Equals, "int")
	c.Check(section.Fields[1].FieldValue, check.Equals, schema.FloatValue{Value: 1})
	c.Check(section.Fields[2].Key, check.Equals, "float")
	c.Check(section.Fields[2].FieldValue, check.Equals, schema.FloatValue{Value: 1.1})
	c.Check(section.Fields[3].Key, check.Equals, "bool")
	c.Check(section.Fields[3].FieldValue, check.Equals, schema.BoolValue{Value: true})
	c.Check(section.Fields[4].Key, check.Equals, "stringArray")
	c.Check(section.Fields[4].FieldValue, check.DeepEquals, schema.StringListValue{Value: []string{"value1", "value2"}})
}

func (s *IniSuite) TestFileDoesNotExist(c *check.C) {
	store := &IniStore{
		source:       "nonexistent.ini",
		pathResolver: &MockPathResolver{path: "nonexistent.ini"},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
	}

	_, err := store.LoadFromSource(section, sectionSchema)
	c.Check(err, check.IsNil)
}

func (s *IniSuite) TestFieldVersions(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
field1=value1
field2=value2
`)
	c.Assert(err, check.IsNil)
	f.Close()

	hash, err := getFileHash(f.Name())
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Fields: []schema.FieldSchema{
			{
				Name:      "field1",
				ValueType: schema.StringType,
			},
			{
				Name:      "field2",
				ValueType: schema.StringType,
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)

	c.Assert(section.Fields, check.HasLen, 2)
	for _, field := range section.Fields {
		c.Check(field.Version, check.Equals, hash)
	}
}

func (s *IniSuite) TestMultiValuedSectionVersions(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2
`)
	c.Assert(err, check.IsNil)
	f.Close()

	hash, err := getFileHash(f.Name())
	c.Assert(err, check.IsNil)
	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 1)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Check(section1.Version, check.Equals, hash)
}

func (s *IniSuite) TestUnprocessedSections(c *check.C) {
	rootIni, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(rootIni.Name())

	_, err = rootIni.WriteString(`
[section1]
field1=value1
field2=value2
`)
	c.Assert(err, check.IsNil)
	rootIni.Close()

	section2Ini, err := os.CreateTemp("", "section2.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(section2Ini.Name())

	_, err = section2Ini.WriteString(`
field3=value3
`)
	c.Assert(err, check.IsNil)
	section2Ini.Close()

	rootStore := &IniStore{
		source:       rootIni.Name(),
		pathResolver: &MockPathResolver{path: rootIni.Name()},
	}

	section2Store := &IniStore{
		source:       section2Ini.Name(),
		pathResolver: &MockPathResolver{path: section2Ini.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
			{
				Key: "section2",
				Fields: []schema.FieldSchema{
					{
						Name:      "field3",
						ValueType: schema.StringType,
					},
				},
				Sections: []schema.SectionSchema{
					{
						Key:    "nested",
						Source: section2Ini.Name(),
						Fields: []schema.FieldSchema{
							{
								Name:      "field3",
								ValueType: schema.StringType,
							},
						},
					},
				},
			},
		},
	}

	unprocessed, err := rootStore.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Assert(unprocessed, check.HasLen, 1)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 2)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field2")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
	section2 := section.Sections[1]
	c.Check(section2.Key, check.Equals, "section2")
	c.Check(section2.Fields, check.HasLen, 0)
	c.Assert(section2.Sections, check.HasLen, 1)
	section2Nested := section2.Sections[0]
	c.Check(section2Nested.Key, check.Equals, "nested")
	c.Assert(section2Nested.Fields, check.HasLen, 0)

	unprocessedSection := unprocessed[0].Section
	unprocessedSectionSchema := unprocessed[0].Schema
	c.Check(unprocessedSectionSchema.Key, check.Equals, "nested")
	c.Check(unprocessedSection, check.Equals, section2Nested)

	unprocessed, err = section2Store.LoadFromSource(unprocessedSection, unprocessedSectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)

	c.Check(section2Nested.Key, check.Equals, "nested")
	c.Assert(section2Nested.Fields, check.HasLen, 1)
	c.Check(section2Nested.Fields[0].Key, check.Equals, "field3")
	c.Check(section2Nested.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value3"})
}

func (s *IniSuite) TestInvalidFieldValues(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
float=notafloat
bool=notabool
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Fields: []schema.FieldSchema{
			{
				Name:      "float",
				ValueType: schema.FloatType,
			},
			{
				Name:      "bool",
				ValueType: schema.BoolType,
			},
		},
	}

	_, err = store.LoadFromSource(section, sectionSchema)
	c.Check(err, check.IsNil)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 2)
	c.Check(section.Fields[0].Key, check.Equals, "float")
	c.Check(section.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "notafloat"})
	c.Check(section.Fields[1].Key, check.Equals, "bool")
	c.Check(section.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "notabool"})
}

func (s *IniSuite) TestUnrecognizedFieldKeys(c *check.C) {
	//unrecognized keys should still be returned as fields
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
field1=value1
field2=value2
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Fields: []schema.FieldSchema{
			{
				Name:      "field1",
				ValueType: schema.StringType,
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 2)
	c.Check(section.Fields[0].Key, check.Equals, "field1")
	c.Check(section.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section.Fields[1].Key, check.Equals, "field2")
	c.Check(section.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
}

func (s *IniSuite) TestUnrecognizedSections(c *check.C) {
	//unrecognized sections should still be returned as sections
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2
[section2]
field1=value1
field2=value2
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Check(unprocessed, check.HasLen, 0)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 2)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field2")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
	section2 := section.Sections[1]
	c.Check(section2.Key, check.Equals, "section2")
	c.Assert(section2.Fields, check.HasLen, 2)
	c.Check(section2.Fields[0].Key, check.Equals, "field1")
	c.Check(section2.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section2.Fields[1].Key, check.Equals, "field2")
	c.Check(section2.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
}

func (s *IniSuite) TestUnrecognizedFieldInMultiValuedSection(c *check.C) {
	//unrecognized keys should still be returned as fields
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2
[section2]
field1=value1
field2=value2
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	section := &Section{}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	unprocessed, err := store.LoadFromSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	c.Assert(unprocessed, check.HasLen, 0)

	c.Check(section.Key, check.Equals, "iniSection")
	c.Assert(section.Fields, check.HasLen, 0)
	c.Assert(section.Sections, check.HasLen, 2)
	section1 := section.Sections[0]
	c.Check(section1.Key, check.Equals, "section1")
	c.Assert(section1.Fields, check.HasLen, 2)
	c.Check(section1.Fields[0].Key, check.Equals, "field1")
	c.Check(section1.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section1.Fields[1].Key, check.Equals, "field2")
	c.Check(section1.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
	section2 := section.Sections[1]
	c.Check(section2.Key, check.Equals, "section2")
	c.Assert(section2.Fields, check.HasLen, 2)
	c.Check(section2.Fields[0].Key, check.Equals, "field1")
	c.Check(section2.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "value1"})
	c.Check(section2.Fields[1].Key, check.Equals, "field2")
	c.Check(section2.Fields[1].FieldValue, check.Equals, schema.StringValue{Value: "value2"})
}

func (s *IniSuite) TestSaveToSource(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
unsupported_field=value2
field2=value2
[section2]
unsupported_field=value2
field1=value1`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key:     "section1",
				Version: "some_old_hash",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "value2"},
						Version:    "some_old_hash",
					},
				},
			},
			{
				Key:     "section2",
				Version: "some_old_hash",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section1]
field1            = new value1
unsupported_field = value2
field2            = value2

[section2]
unsupported_field = value2
field1            = new value1
`)

	// section should have the updated version hash
	hash, err := getFileHash(f.Name())
	c.Assert(err, check.IsNil)

	c.Check(section.Sections[0].Version, check.Equals, hash)
	c.Check(section.Sections[1].Version, check.Equals, hash)

	for _, field := range section.Sections[0].Fields {
		c.Check(field.Version, check.Equals, hash)
	}
	for _, field := range section.Sections[1].Fields {
		c.Check(field.Version, check.Equals, hash)
	}
}

func (s *IniSuite) TestSaveToSourceNewSection(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`[section1]
field1=value1
field2=value2
unsupported_field=value2
[section2]
field1=value1
unsupported_field=value2`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
			{
				Key: "section2",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
			{
				Key: "section3",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "value2"},
						Version:    "some_old_hash",
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
						Version:    "some_old_hash",
					},
				},
			},
			{
				Key: "section3",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section1]
field1            = new value1
field2            = value2
unsupported_field = value2

[section2]
field1            = value1
unsupported_field = value2

[section3]
field1 = new value1
`)
}

func (s *IniSuite) TestSaveToSourceIgnoreFieldsNotInSchema(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2
`)
	c.Assert(err, check.IsNil)
	f.Close()

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value1"},
						Version:    "some_old_hash",
					},
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "new value2"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section1]
field1 = value1
field2 = new value2
`)
}

func (s *IniSuite) TestSaveToSourceRenameExistingSections(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
unsupported_field=value2
[section2]
field1=value2
unsupported_field=value2`)
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key:    "section3",
				oldKey: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value2"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section3]
field1            = new value1
unsupported_field = value2

[section2]
field1            = value2
unsupported_field = value2
`)
}

func (s *IniSuite) TestSaveToSourceRemoveExistingSections(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
[section2]
field1=value2`)
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
			{
				Key: "section2",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "value2"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section2]
field1 = value2
`)
}

func (s *IniSuite) TestSaveToSourceRemoveExistingFields(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2`)
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "value2"},
						Version:    "some_old_hash"},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section1]
field2 = value2
`)
}

func (s *IniSuite) TestSaveToSourceMultiValuedSections(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
[section2]
field1=value2`)
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value2"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section1]
field1 = new value1

[section2]
field1 = new value2
`)
}

func (s *IniSuite) TestSaveToSourceRemoveFieldsFromMultiValuedSections(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[section1]
field1=value1
field2=value2`)
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section1]
field1 = new value1
`)
}

func (s *IniSuite) TestSaveToSourceRemoveMultiValuedSections(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
[root]
field1=value1
[section1]
field1=value1
[section2]
field1=value2`)
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key: "root",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key: "root",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value2"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[root]
field1 = new value1

[section2]
field1 = new value2
`)
}

func (s *IniSuite) TestSaveToSourceIgnoreChildSectionsWithDifferentSource(c *check.C) {
	rootIni, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(rootIni.Name())

	_, err = rootIni.WriteString(`
[section1]
field1=value1
`)
	c.Assert(err, check.IsNil)
	rootIni.Close()

	section2Ini, err := os.CreateTemp("", "section2.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(section2Ini.Name())

	_, err = section2Ini.WriteString(`
field1=value2
`)
	c.Assert(err, check.IsNil)
	section2Ini.Close()

	store := &IniStore{
		source:       rootIni.Name(),
		pathResolver: &MockPathResolver{path: rootIni.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key:    "iniSection",
		Source: rootIni.Name(),
		Sections: []schema.SectionSchema{
			{
				Key: "section1",
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
			{
				Key:    "section2",
				Source: section2Ini.Name(),
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
				},
			},
			{
				Key: "section2",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value2"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	hash, err := getFileHash(rootIni.Name())
	c.Assert(err, check.IsNil)
	sectionOne := section.Sections[0]
	c.Check(sectionOne.Key, check.Equals, "section1")
	c.Assert(sectionOne.Fields, check.HasLen, 1)
	c.Check(sectionOne.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionOne.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "new value1"})
	c.Check(sectionOne.Fields[0].Version, check.Equals, hash)

	data, err := os.ReadFile(rootIni.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `[section1]
field1 = new value1
`)

	sectionTwo := section.Sections[1]
	c.Check(sectionTwo.Key, check.Equals, "section2")
	c.Assert(sectionTwo.Fields, check.HasLen, 1)
	c.Check(sectionTwo.Fields[0].Key, check.Equals, "field1")
	c.Check(sectionTwo.Fields[0].FieldValue, check.Equals, schema.StringValue{Value: "new value2"})
	c.Check(sectionTwo.Fields[0].Version, check.Equals, "some_old_hash")
	sectionTwoSchema := sectionSchema.Sections[1]
	err = store.SaveToSource(sectionTwo, &sectionTwoSchema)
	c.Assert(err, check.IsNil)

	data, err = os.ReadFile(section2Ini.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `
field1=value2
`)
}

func (s *IniSuite) TestSaveToSourceAllFieldTypes(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
string=value1
float=1.1
bool=1
string-list=value1,value2
`)
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Fields: []schema.FieldSchema{
			{
				Name:      "string",
				ValueType: schema.StringType,
			},
			{
				Name:      "float",
				ValueType: schema.FloatType,
			},
			{
				Name:      "bool",
				ValueType: schema.BoolType,
			},
			{
				Name:      "string-list",
				ValueType: schema.StringListType,
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Fields: []*Field{
			{
				Key:        "string",
				FieldValue: schema.StringValue{Value: "new value1"},
				Version:    "some_old_hash",
			},
			{
				Key:        "float",
				FieldValue: schema.FloatValue{Value: 2.2},
				Version:    "some_old_hash",
			},
			{
				Key:        "bool",
				FieldValue: schema.BoolValue{Value: false},
				Version:    "some_old_hash",
			},
			{
				Key:        "string-list",
				FieldValue: schema.StringListValue{Value: []string{"new value1", "new value2"}},
				Version:    "some_old_hash",
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())

	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `string      = new value1
float       = 2.2
bool        = 0
string-list = new value1,new value2
`)

	hash, err := getFileHash(f.Name())
	c.Assert(err, check.IsNil)

	for _, field := range section.Fields {
		c.Check(field.Version, check.Equals, hash)
	}
}

func (s *IniSuite) TestSaveToSourcePreserveComments(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
# "global" comment

; section comment
[section1]
# field comment
field1=value1
field2=value2 # inline comment
`)
	c.Assert(err, check.IsNil)

	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key:    "section2",
				oldKey: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "new value2"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}

	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `# "global" comment
; section comment
[section2]
# field comment
field1 = new value1
field2 = new value2
`)
}

// func (s *IniSuite) TestSaveToSourcePreservesCommentsOnRemovedSectionsAndFields(c *check.C) {
// 	f, err := os.CreateTemp("", "test.ini")
// 	c.Assert(err, check.IsNil)
// 	defer os.Remove(f.Name())

// 	_, err = f.WriteString(`
// # section comment
// [section1]
// field1=value1 # field1 comment
// field2=value2

// [section2]
// field1=value1
// field2=value2 # field2 comment
// # last comment
// field3=value3

// # last section
// [section3]
// field1=value1
// `)
// 	c.Assert(err, check.IsNil)

// 	store := &IniStore{
// 		source:       f.Name(),
// 		pathResolver: &MockPathResolver{path: f.Name()},
// 	}

// 	sectionSchema := &schema.SectionSchema{
// 		Key: "iniSection",
// 		Sections: []schema.SectionSchema{
// 			{
// 				Key:         "",
// 				MultiValued: true,
// 				Fields: []schema.FieldSchema{
// 					{
// 						Name:      "field1",
// 						ValueType: schema.StringType,
// 					},
// 					{
// 						Name:      "field2",
// 						ValueType: schema.StringType,
// 					},
// 					{
// 						Name:      "field3",
// 						ValueType: schema.StringType,
// 					},
// 				},
// 			},
// 		},
// 	}

// 	section := &Section{
// 		Key: "iniSection",
// 		Sections: []*Section{
// 			{
// 				Key: "section2",
// 				Fields: []*Field{
// 					{
// 						Key:        "field1",
// 						FieldValue: schema.StringValue{Value: "new value1"},
// 						Version:    "some_old_hash",
// 					},
// 					{
// 						Key:        "field2",
// 						FieldValue: schema.StringValue{Value: "new value2"},
// 						Version:    "some_old_hash",
// 					},
// 				},
// 			},
// 		},
// 	}

// 	err = store.SaveToSource(section, sectionSchema)
// 	c.Assert(err, check.IsNil)

// 	data, err := os.ReadFile(f.Name())
// 	c.Assert(err, check.IsNil)

// 	c.Check(string(data), check.Equals, `
// # section comment
// # field1 comment
// # last section
// [section2]
// field1=new value1
// # field2 comment
// # last comment
// field2=new value2
// `)
// }

func (s *IniSuite) TestRenameSectionPreservesComments(c *check.C) {
	f, err := os.CreateTemp("", "test.ini")
	c.Assert(err, check.IsNil)
	defer os.Remove(f.Name())

	_, err = f.WriteString(`
# section comment
[section1]
field1=value1 # field1 comment
field2=value2 # field2 comment
`)
	c.Assert(err, check.IsNil)
	store := &IniStore{
		source:       f.Name(),
		pathResolver: &MockPathResolver{path: f.Name()},
	}
	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Sections: []schema.SectionSchema{
			{
				Key:         "",
				MultiValued: true,
				Fields: []schema.FieldSchema{
					{
						Name:      "field1",
						ValueType: schema.StringType,
					},
					{
						Name:      "field2",
						ValueType: schema.StringType,
					},
				},
			},
		},
	}
	section := &Section{
		Key: "iniSection",
		Sections: []*Section{
			{
				Key:    "section2",
				oldKey: "section1",
				Fields: []*Field{
					{
						Key:        "field1",
						FieldValue: schema.StringValue{Value: "new value1"},
						Version:    "some_old_hash",
					},
					{
						Key:        "field2",
						FieldValue: schema.StringValue{Value: "new value2"},
						Version:    "some_old_hash",
					},
				},
			},
		},
	}
	err = store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)
	data, err := os.ReadFile(f.Name())
	c.Assert(err, check.IsNil)
	// Inline comments were treated as part of the value
	c.Check(string(data), check.Equals, `# section comment
[section2]
field1 = new value1
field2 = new value2
`)
}

func (s *IniSuite) TestSaveToSourceCreatesFileIfItDoesntExist(c *check.C) {
	f := filepath.Join(os.TempDir(), "test.ini")
	defer os.Remove(f)

	store := &IniStore{
		source:       f,
		pathResolver: &MockPathResolver{path: f},
	}

	sectionSchema := &schema.SectionSchema{
		Key: "iniSection",
		Fields: []schema.FieldSchema{
			{
				Name:      "field1",
				ValueType: schema.StringType,
			},
		},
	}

	section := &Section{
		Key: "iniSection",
		Fields: []*Field{
			{
				Key:        "field1",
				FieldValue: schema.StringValue{Value: "new value1"},
				Version:    "some_old_hash",
			},
		},
	}

	err := store.SaveToSource(section, sectionSchema)
	c.Assert(err, check.IsNil)

	data, err := os.ReadFile(f)
	c.Assert(err, check.IsNil)
	c.Check(string(data), check.Equals, `field1 = new value1
`)

	hash, err := getFileHash(f)
	c.Assert(err, check.IsNil)

	for _, field := range section.Fields {
		c.Check(field.Version, check.Equals, hash)
	}
}

func getFileHash(filePath string) (hash string, err error) {
	out, err := exec.Command("sha256sum", filePath).Output()
	hash = string(out[:64])
	return
}

func TestIni(t *testing.T) {
	_ = check.Suite(&IniSuite{})
	check.TestingT(t)
}
