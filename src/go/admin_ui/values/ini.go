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
	"strings"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"gopkg.in/ini.v1"
)

type IniStore struct {
	unprocessed  []UnprocessedSection
	source       string
	pathResolver PathResolver
	iniFile      *ini.File
	sha          string
}

func (s *IniStore) LoadFromSource(section *Section, sectionSchema schema.SectionSchema) ([]UnprocessedSection, error) {
	if _, err := os.Stat(s.pathResolver.ResolvePath(s.source)); err != nil {
		if errors.Is(err, fs.ErrNotExist) {
			slog.Debug(fmt.Sprintf("File %s does not exist", s.pathResolver.ResolvePath(s.source)))
			s.iniFile = ini.Empty()
		} else {
			return nil, err
		}
	} else {
		if err := s.calculateFileHash(); err != nil {
			return nil, err
		}
		iniCfg, err := ini.Load(s.pathResolver.ResolvePath(s.source))
		if err != nil {
			return nil, err
		}
		s.iniFile = iniCfg
	}
	section.Key = sectionSchema.Key
	if len(sectionSchema.Fields) > 0 {
		s.loadSection(section, sectionSchema, s.iniFile.Section(""))
	}

	s.sectionVisitor(sectionSchema, []string{}, section)

	return s.unprocessed, nil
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

func (s *IniStore) sectionVisitor(sectionSchema schema.SectionSchema, key []string, parent *Section) {
	for _, childSchema := range sectionSchema.Sections {
		if childSchema.Source != "" {
			section := &Section{}
			s.unprocessed = append(s.unprocessed, UnprocessedSection{
				Schema:  childSchema,
				Section: section,
			})
			parent.Sections = append(parent.Sections, section)
			continue
		}

		if childSchema.MultiValued {
			iniSections := s.getChildSections(key)
			for _, iniSection := range iniSections {
				section := &Section{Key: strings.Split(iniSection.Name(), ".")[len(key)]}
				s.loadSection(section, childSchema, iniSection)
				parent.Sections = append(parent.Sections, section)
			}
		} else {
			key = append(key, childSchema.Key)
			section := &Section{Key: childSchema.Key}
			s.loadSection(section, childSchema, s.iniFile.Section(strings.Join(key, ".")))
			parent.Sections = append(parent.Sections, section)
			s.sectionVisitor(childSchema, key, section)
		}
	}
}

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

func (s *IniStore) loadSection(section *Section, sectionSchema schema.SectionSchema, iniSection *ini.Section) {
	if iniSection == nil {
		return
	}
	for _, field := range sectionSchema.Fields {
		if !iniSection.HasKey(field.Name) {
			continue
		}
		value := iniSection.Key(field.Name)
		hasParseError := false
		switch field.ValueType {
		case schema.StringType:
			value := value.String()
			section.Fields = append(section.Fields, &Field{
				Key:        field.Name,
				FieldValue: schema.StringValue{Value: value},
				Version:    s.sha,
			})
		case schema.BoolType:
			// value.Bool() is too permissive
			v, err := func() (bool, error) {
				if value.String() == "1" {
					return true, nil
				} else if value.String() == "0" {
					return false, nil
				}
				return false, errors.New("invalid bool value")
			}()
			if err == nil {
				section.Fields = append(section.Fields, &Field{
					Key:        field.Name,
					FieldValue: schema.BoolValue{Value: v},
					Version:    s.sha,
				})
			} else {
				hasParseError = true
			}
		case schema.FloatType:
			v, err := value.Float64()
			if err == nil {
				section.Fields = append(section.Fields, &Field{
					Key:        field.Name,
					FieldValue: schema.FloatValue{Value: v},
					Version:    s.sha,
				})
			} else {
				hasParseError = true
			}
		case schema.StringListType:
			value := value.Strings(",")
			section.Fields = append(section.Fields, &Field{
				Key:        field.Name,
				FieldValue: schema.StringListValue{Value: value},
				Version:    s.sha,
			})
		}
		if hasParseError {
			slog.Error(fmt.Sprintf("Error parsing value %s for field %s", value.String(), field.Name))
			section.Fields = append(section.Fields, &Field{
				Key:        field.Name,
				FieldValue: schema.StringValue{Value: value.String()},
				Version:    s.sha,
			})
		}
	}
}

type PathResolver interface {
	ResolvePath(path string) string
}

type DefaultPathResolver struct{}

func (r *DefaultPathResolver) ResolvePath(path string) string {
	return fmt.Sprintf("/etc/rstudio/%s", path)
}
