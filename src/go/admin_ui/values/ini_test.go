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
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"gopkg.in/check.v1"
)

type IniSuite struct{}

type MockPathResolver struct {
	path string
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

	// Run sha256sum from the command line to get the hash of the file
	out, err := exec.Command("sha256sum", f.Name()).Output()
	c.Assert(err, check.IsNil)
	hash := string(out[:64])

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

func TestIni(t *testing.T) {
	_ = check.Suite(&IniSuite{})
	check.TestingT(t)
}
