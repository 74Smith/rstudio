/*
 * ini.go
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
	"crypto/sha256"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"log/slog"
	"os"
	"path/filepath"
	"strconv"
	"strings"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"golang.org/x/sys/unix"
	"gopkg.in/ini.v1"
)

type IniStore struct {
	unprocessed  []UnprocessedSection
	source       string
	pathResolver PathResolver
	iniFile      *ini.File
	saveFile     *ini.File
	sha          string
	saveError    error
}

func (s *IniStore) LoadFromSource(section *Section, sectionSchema *schema.SectionSchema) ([]UnprocessedSection, error) {
	if err := s.loadFile(); err != nil {
		return nil, err
	}
	section.Key = sectionSchema.Key
	if len(sectionSchema.Fields) > 0 {
		s.loadSectionFromSchema(section, sectionSchema, s.iniFile.Section(""))
	}

	s.sectionVisitor(sectionSchema, []string{}, section)

	return s.unprocessed, nil
}

func (s *IniStore) SaveToSource(section *Section, sectionSchema *schema.SectionSchema) error {
	if len(section.Fields) == 0 && len(section.Sections) == 0 {
		path := s.pathResolver.ResolvePath(s.source)
		if _, err := os.Stat(path); err == nil {
			err := os.Remove(path)
			if err != nil {
				return err
			}
		}
		return nil
	}

	if err := s.loadFile(); err != nil {
		return err
	}
	s.saveFile = ini.Empty()

	if len(sectionSchema.Fields) > 0 {
		iniSection, err := s.createOrCopyIniSection([]string{}, nil)
		if err != nil {
			return err
		}
		s.saveSectionFromSchema(section, sectionSchema, iniSection)
	}

	s.saveSectionVisitor(sectionSchema, []string{}, section)

	if s.saveError != nil {
		return s.saveError
	}

	err := s.saveFile.SaveTo(s.pathResolver.ResolvePath(s.source))

	if err != nil {
		return err
	}

	if err := s.calculateFileHash(); err != nil {
		return err
	}

	s.updateHashVisitor(section, sectionSchema, sectionSchema.Source)
	return nil
}

func (s *IniStore) loadFile() error {
	if _, err := os.Stat(s.pathResolver.ResolvePath(s.source)); err != nil {
		if errors.Is(err, fs.ErrNotExist) {
			slog.Debug(fmt.Sprintf("File %s does not exist", s.pathResolver.ResolvePath(s.source)))
			s.iniFile = ini.Empty()
		} else {
			return err
		}
	} else {
		if err := s.calculateFileHash(); err != nil {
			return err
		}
		iniCfg, err := ini.LoadSources(ini.LoadOptions{
			IgnoreInlineComment:    true,
			AllowShadows:           true,
			AllowNonUniqueSections: true,
		}, s.pathResolver.ResolvePath(s.source))
		if err != nil {
			return err
		}
		s.iniFile = iniCfg
	}
	return nil
}

func (s *IniStore) calculateFileHash() error {
	path := s.pathResolver.ResolvePath(s.source)
	file, err := os.Open(path)
	if err != nil {
		slog.Error(fmt.Sprintf("Error opening file %s: %s", path, err))
		return err
	}
	defer file.Close()

	hash := sha256.New()
	if _, err := io.Copy(hash, file); err != nil {
		slog.Error(fmt.Sprintf("Error generating hash for file %s: %s", path, err))
		return err
	}

	s.sha = fmt.Sprintf("%x", hash.Sum(nil))
	return nil
}

func (s *IniStore) sectionVisitor(sectionSchema *schema.SectionSchema, key []string, parent *Section) {
	schemaSections := make(map[string]*schema.SectionSchema)
	if sectionSchema != nil {
		for _, sectionSchema := range sectionSchema.Sections {
			schemaSections[sectionSchema.Key] = &sectionSchema
		}
	}
	for _, iniSection := range s.getChildSections(key) {
		childSchema, ok := schemaSections[iniSectionKey(iniSection)]
		if !ok {
			// If we didn't find a schema for this section, either
			// it's a multi-valued section or it has no schema
			section := &Section{Key: iniSectionKey(iniSection)}
			multiValueSchema, ok := schemaSections[""]
			if ok {
				s.loadSectionFromSchema(section, multiValueSchema, iniSection)
			} else {
				// Even if there is no schema for this section, we still want to load the fields
				// so it can go through validation later
				s.loadSection(section, iniSection)
			}
			parent.Sections = append(parent.Sections, section)
			s.sectionVisitor(nil, append(key, iniSection.Name()), section)
		} else {
			if childSchema.Source != "" {
				continue
			}
			delete(schemaSections, childSchema.Key)
			section := &Section{Key: childSchema.Key}
			s.loadSectionFromSchema(section, childSchema, iniSection)
			parent.Sections = append(parent.Sections, section)
			s.sectionVisitor(childSchema, append(key, childSchema.Key), section)
		}
	}

	for _, sectionSchema := range schemaSections {
		// Drill down into the section to see if it has a source somewhere in it's
		// hierarchy. If it does, we need to populate the tree up to that point
		// so that it can be added to the unprocessed list
		if !sectionSchemaHasSource(sectionSchema) || sectionSchema.Key == "" {
			continue
		}
		section := &Section{
			Key: sectionSchema.Key,
		}
		if sectionSchema.Source != "" {
			s.unprocessed = append(s.unprocessed, UnprocessedSection{
				Schema:  sectionSchema,
				Section: section,
			})
		}
		s.sectionVisitor(sectionSchema, append(key, sectionSchema.Key), section)
		parent.Sections = append(parent.Sections, section)
	}
}

// saveSectionVisitor contains the logic for navigating the configuration tree and saving
// values back to an INI file. It is called recursively for each section in the tree.
// For sections that exist in the schema, it will either:
//   - Add or update the section to the INI file if it has no source
//   - Remove the section from the INI file if it does not exist in the section tree
//
// Sections not in the schema are ignored, however if the section schema is multi-valued, all sections
// not already accounted for in the schema at the current level will be treated as a part of the multi-valued section.
func (s *IniStore) saveSectionVisitor(sectionSchema *schema.SectionSchema, key []string, parent *Section) {
	sectionSchemaMap := make(map[string]*schema.SectionSchema)
	for _, section := range sectionSchema.Sections {
		sectionSchemaMap[section.Key] = &section
	}

	for _, section := range parent.Sections {
		newKey := append(key, section.Key)
		if sectionSchema, ok := sectionSchemaMap[section.Key]; !ok {
			// If the section is not in the schema, it is either a multi-valued section or has no schema
			multiValueSchema, ok := sectionSchemaMap[""]
			if ok {
				var oldKey *[]string
				if section.oldKey != "" {
					oldKey = &[]string{}
					*oldKey = key
					*oldKey = append(*oldKey, section.oldKey)
				}
				iniSection, err := s.createOrCopyIniSection(append(key, section.Key), oldKey)
				if err != nil {
					return
				}
				s.saveSectionFromSchema(section, multiValueSchema, iniSection)
			} else {
				// If the section has no schema, something went wrong elsewhere in the code, just ignore it
				continue
			}
		} else {
			if sectionSchema.Source != "" {
				continue
			}
			iniSection, err := s.createOrCopyIniSection(newKey, nil)
			if err != nil {
				return
			}
			s.saveSectionFromSchema(section, sectionSchema, iniSection)
			s.saveSectionVisitor(sectionSchema, newKey, section)
		}
	}
}

// createOrCopyIniSection creates a new section in the save file and copies existing content from the current file.
// It takes a section key path (as string parts) and an optional old key path.
// If oldKey is provided, it uses that path to find the source section in the current file.
// Otherwise, it uses the key path to find the source section.
// The function creates a new section in the save file, copying over any comments and key-value pairs
// from the source section if it exists.
// Returns the newly created section and any error encountered during the section creation.
func (s *IniStore) createOrCopyIniSection(key []string, oldKey *[]string) (*ini.Section, error) {
	newName := strings.Join(key, ".")
	currName := newName
	if oldKey != nil {
		currName = strings.Join(*oldKey, ".")
	}
	currIniSection := s.iniFile.Section(currName)
	var iniSection *ini.Section
	var err error
	if newName != "" {
		iniSection, err = s.saveFile.NewSection(newName)
	} else {
		iniSection = s.saveFile.Section("")
	}
	if err != nil {
		s.saveError = err
		return nil, err
	}
	if currIniSection != nil {
		iniSection.Comment = currIniSection.Comment
		for _, key := range currIniSection.Keys() {
			iniSection.NewKey(key.Name(), key.String())
			iniSection.Key(key.Name()).Comment = key.Comment
		}
	}
	return iniSection, err
}

func (s *IniStore) updateHashVisitor(section *Section, sectionSchema *schema.SectionSchema, expectedSource string) {
	if sectionSchema.Source != "" && sectionSchema.Source != expectedSource {
		return
	}
	if sectionSchema.MultiValued {
		section.Version = s.sha
	}
	for _, field := range section.Fields {
		field.Version = s.sha
	}
	sectionSchemaMap := make(map[string]*schema.SectionSchema)
	for _, sectionSchema := range sectionSchema.Sections {
		sectionSchemaMap[sectionSchema.Key] = &sectionSchema
	}
	for _, child := range section.Sections {
		childSchema, ok := sectionSchemaMap[child.Key]
		if !ok {
			childSchema, ok = sectionSchemaMap[""]
			if !ok {
				continue
			}
		}
		s.updateHashVisitor(child, childSchema, expectedSource)
	}
}

// getChildSections returns a list of INI sections that are children of the specified key.
// When key is empty, it returns all root-level sections (excluding the default section
// and sections with dots in their names).
// When key is not empty, it returns all child sections by joining the key parts with dots
// and using the INI file's ChildSections method.
//
// Parameters:
//   - key: A string slice representing the section path hierarchy. Empty slice means root level.
//
// Returns:
//   - A slice of *ini.Section pointers representing the child sections.
func (s *IniStore) getChildSections(key []string) []*ini.Section {
	if len(key) == 0 {
		// special case, .Sections will get all sections but we only want keys without any dots
		allSections := s.iniFile.Sections()
		var rootSections []*ini.Section
		for _, section := range allSections {
			if strings.Contains(section.Name(), ".") {
				continue
			} else if section.Name() == ini.DefaultSection {
				continue
			}
			rootSections = append(rootSections, section)
		}
		return rootSections
	}
	return s.iniFile.ChildSections(strings.Join(key, "."))
}

func parseBool(value string) (bool, error) {
	if value == "1" {
		return true, nil
	} else if value == "0" {
		return false, nil
	}
	return false, errors.New("invalid bool value")
}

func parseFloat(value string) (float64, error) {
	return strconv.ParseFloat(value, 64)
}

// loadSectionFromSchema loads values from an ini.Section into a Section object based on a schema.
// It processes each key in the ini section, comparing it against the provided schema:
//   - If a key exists in the schema, it attempts to parse the value according to the schema's type
//   - If parsing fails, it falls back to storing the value as a string and logs an error
//   - If a key doesn't exist in the schema, it stores it as a string and logs a debug message
//
// Parameters:
//   - section: The target Section object to populate with fields
//   - sectionSchema: Schema definition for the section
//   - iniSection: Source ini.Section
//
// Supported value types:
//   - StringType: Stored as-is
//   - BoolType: Parsed from "0"/"1" values only
//   - FloatType: Parsed as float64
//   - StringListType: Split by commas into string slices
//
// All fields are tagged with the current version hash from the store.
func (s *IniStore) loadSectionFromSchema(section *Section, sectionSchema *schema.SectionSchema, iniSection *ini.Section) {
	if iniSection == nil {
		return
	}

	if sectionSchema.MultiValued {
		section.Version = s.sha
	}

	fieldSchemaMap := make(map[string]*schema.FieldSchema)
	for _, field := range sectionSchema.Fields {
		fieldSchemaMap[field.Name] = &field
	}

	for _, key := range iniSection.Keys() {
		for _, value := range key.ValueWithShadows() {
			fieldSchema, ok := fieldSchemaMap[key.Name()]
			if !ok {
				slog.Debug(fmt.Sprintf("Field %s not found in schema", key.Name()))
				section.Fields = append(section.Fields, &Field{
					Key:        key.Name(),
					FieldValue: schema.StringValue{Value: value},
					Version:    s.sha,
				})
				continue
			}
			hasParseError := false
			switch fieldSchema.ValueType {
			case schema.StringType:
				section.Fields = append(section.Fields, &Field{
					Key:        fieldSchema.Name,
					FieldValue: schema.StringValue{Value: value},
					Version:    s.sha,
				})
			case schema.BoolType:
				v, err := parseBool(value)
				if err == nil {
					section.Fields = append(section.Fields, &Field{
						Key:        fieldSchema.Name,
						FieldValue: schema.BoolValue{Value: v},
						Version:    s.sha,
					})
				} else {
					hasParseError = true
				}
			case schema.FloatType:
				v, err := parseFloat(value)
				if err == nil {
					section.Fields = append(section.Fields, &Field{
						Key:        fieldSchema.Name,
						FieldValue: schema.FloatValue{Value: v},
						Version:    s.sha,
					})
				} else {
					hasParseError = true
				}
			case schema.StringListType:
				// naive split by comma, this matches the behavior of our C++ code
				value := strings.Split(value, ",")
				section.Fields = append(section.Fields, &Field{
					Key:        fieldSchema.Name,
					FieldValue: schema.StringListValue{Value: value},
					Version:    s.sha,
				})
			}
			if hasParseError {
				slog.Error(fmt.Sprintf("Error parsing value %s for field %s", value, fieldSchema.Name))
				section.Fields = append(section.Fields, &Field{
					Key:        fieldSchema.Name,
					FieldValue: schema.StringValue{Value: value},
					Version:    s.sha,
				})
			}
		}
	}
}

// loadSection loads key-value pairs from an ini.Section into a values.Section.
// It appends each key found in iniSection to the fields slice of section with
// its name as Key and its string representation as FieldValue.
// If iniSection is nil, the function returns without modifying section.
// Each field is stamped with the IniStore's current sha version.
func (s *IniStore) loadSection(section *Section, iniSection *ini.Section) {
	if iniSection == nil {
		return
	}
	for _, key := range iniSection.Keys() {
		for _, value := range key.ValueWithShadows() {
			section.Fields = append(section.Fields, &Field{
				Key:        key.Name(),
				FieldValue: schema.StringValue{Value: value},
				Version:    s.sha,
			})
		}
	}
}

func (s *IniStore) saveSectionFromSchema(section *Section, sectionSchema *schema.SectionSchema, iniSection *ini.Section) {
	if iniSection == nil {
		return
	}
	fieldSchemaMap := make(map[string]*schema.FieldSchema)
	for _, field := range sectionSchema.Fields {
		fieldSchemaMap[field.Name] = &field
	}

	for _, field := range section.Fields {
		fieldSchema, ok := fieldSchemaMap[field.Key]
		if !ok {
			// This should never happen, but if it does, just skip it
			continue
		}
		delete(fieldSchemaMap, field.Key)
		iniValue := iniSection.Key(fieldSchema.Name)
		stringValue := field.FieldValue.String()
		if field.FieldValue.Type() == schema.BoolType {
			if field.FieldValue.(schema.BoolValue).Value {
				stringValue = "1"
			} else {
				stringValue = "0"
			}
		}
		if iniValue == nil {
			_, err := iniSection.NewKey(fieldSchema.Name, stringValue)
			if err != nil {
				s.saveError = err
				return
			}
		} else {
			iniValue.SetValue(stringValue)
		}
	}

	for _, fieldSchema := range fieldSchemaMap {
		iniSection.DeleteKey(fieldSchema.Name)
	}
}

// iniSectionKey returns the last part of an ini.Section's name.
//
// e.g. "section1.section2.section3" -> "section3"
func iniSectionKey(iniSection *ini.Section) string {
	key := strings.Split(iniSection.Name(), ".")
	return key[len(key)-1]
}

func sectionSchemaHasSource(sectionSchema *schema.SectionSchema) bool {
	if sectionSchema.Source != "" {
		return true
	}
	for _, section := range sectionSchema.Sections {
		if sectionSchemaHasSource(&section) {
			return true
		}
	}
	return false
}

type PathResolver interface {
	ResolvePath(path string) string
	ResolveExisting(path string) string
}

type DefaultPathResolver struct{}

func resolvePath(path string) (string, bool) {
	if rstudioConfigDir := os.Getenv("RSTUDIO_CONFIG_DIR"); rstudioConfigDir != "" {
		fullPath := filepath.Join(rstudioConfigDir, path)
		_, err := os.Stat(fullPath)
		return fullPath, err == nil
	}

	configDirs := strings.Split(os.Getenv("XDG_CONFIG_DIRS"), ":")
	configDirs = append(configDirs, "/etc")
	writablePath := ""

	for _, configDir := range configDirs {
		if configDir == "" {
			continue
		}
		fullPath := fmt.Sprintf("%s/rstudio/%s", configDir, path)
		if _, err := os.Stat(fullPath); err == nil {
			// If the file exists, use it.
			return fullPath, true
		}
		if writablePath == "" && unix.Access(fullPath, unix.W_OK) == nil {
			// If the file does not exist, keep track of the highest-priority place where we can write
			writablePath = fullPath
		}
	}

	if writablePath == "" {
		// If we don't find anything and can't write anywhere, return the default path
		// The rest of the code will deal with the lack of write permissions
		return fmt.Sprintf("/etc/rstudio/%s", path), false
	}

	// If none of the config paths contain a file, return the highest-priority writable path
	return writablePath, false
}

func (r *DefaultPathResolver) ResolveExisting(path string) string {
	resolved, exists := resolvePath(path)
	if exists {
		return resolved
	}
	return ""
}

func (r *DefaultPathResolver) ResolvePath(path string) string {
	resolved, _ := resolvePath(path)
	return resolved
}
