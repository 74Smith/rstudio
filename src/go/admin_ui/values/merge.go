/*
 * merge.go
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
	"log/slog"
	"regexp"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/messages"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values/validation_errors"
)

// MergeUpdate merges a partial update with an existing config into a new config object.
//
// It processes fields and nested sections, handling cases like renaming, removing,
// adding new items, and updating existing ones.
//
// Fields are merged using unordered maps, so the ordering of fields in the output object
// is not guaranteed to match the input order. Sections, however, are merged in order.
//
// The function performs the following operations:
//
//  1. Updates the section key (with rename if specified)
//  1. Validates input for duplicate keys in fields and sections
//  1. Merges fields from both sources, with partialUpdate taking precedence
//  1. Determines if any fields have version mismatches (for Optimistic Concurrency Control)
//  1. Recursively merges nested sections
//  1. Tracks validation errors and updates error types
//
// Parameters:
//   - partialUpdate: The partial update section containing changes to apply
//   - inConfig: The original source section to merge from
//   - outConfig: The destination section where the merged result is stored
//
// Any validation errors encountered during the merge process are added to the relevant sections or fields
// in the outConfig object.
//
// Returns:
//   - The merged configuration object
//   - A boolean indicating if any validation errors were encountered
func MergeUpdate(partialUpdate *Section, inConfig *Section) (*Section, bool) {
	outConfig := &Section{}
	sectionKeyRegex, err := regexp.Compile(`^(\*|@?[\d\w-]+)$`)
	if err != nil {
		slog.Error("failed to compile section key regex, validation of section keys will not work correctly", "error", err)
	}
	v := &Merge{
		hasValidationErrors: false,
		sectionKeyRegex:     sectionKeyRegex,
	}
	v.mergePartialUpdate(partialUpdate, inConfig, outConfig)
	return outConfig, v.hasValidationErrors
}

type Merge struct {
	hasValidationErrors bool
	sectionKeyRegex     *regexp.Regexp
}

func (v *Merge) mergePartialUpdate(partialUpdate *Section, inConfig *Section, outConfig *Section) {

	outConfig.Key = inConfig.Key
	if partialUpdate.Rename != "" {
		err := v.validateSectionKey(partialUpdate.Rename)
		if err != nil {
			outConfig.ValidationErrors = append(outConfig.ValidationErrors, err)
		}
		outConfig.Key = partialUpdate.Rename
		outConfig.oldKey = inConfig.Key
	}

	if partialUpdate.Version != inConfig.Version {
		outConfig.ValidationErrors = append(outConfig.ValidationErrors,
			messages.NewVersionMismatchError(inConfig.Key, "section", inConfig.Version, partialUpdate.Version))
		v.hasValidationErrors = true
	}
	outConfig.Version = partialUpdate.Version

	// Collect fields from both sources
	partialFieldsMap := make(map[string]*Field)
	for _, field := range partialUpdate.Fields {
		if field, ok := partialFieldsMap[field.Key]; ok {
			outConfig.ValidationErrors = append(outConfig.ValidationErrors,
				messages.NewDuplicateFieldError(field.Key))
			v.hasValidationErrors = true
		}
		partialFieldsMap[field.Key] = field
	}
	inFieldsMap := make(map[string]*Field)
	for _, field := range inConfig.Fields {
		inFieldsMap[field.Key] = field
	}

	for key, field := range inFieldsMap {
		if partialField, ok := partialFieldsMap[key]; ok {
			// Remove the field here so we can check later for any new fields
			// that were not in the original config that we need to append
			delete(partialFieldsMap, key)
			if partialField.Remove {
				continue
			}
			if field.Version != partialField.Version {
				partialField.ValidationErrors = append(partialField.ValidationErrors,
					messages.NewVersionMismatchError(field.Key, "field", field.Version, partialField.Version))
				v.hasValidationErrors = true
			}
			outConfig.Fields = append(outConfig.Fields, partialField)
		} else {
			// Append the field if it was not in the partial update
			outConfig.Fields = append(outConfig.Fields, field)
		}
	}

	// Append any new fields that were not in the original config
	for _, field := range partialFieldsMap {
		if field.Remove {
			continue
		}
		outConfig.Fields = append(outConfig.Fields, field)
	}

	// Used to track which sections in the partial update were already added
	// Used to track duplicates in the input config
	mappedInSections := make(map[string]*Section)
	for _, section := range inConfig.Sections {
		if _, ok := mappedInSections[section.Key]; ok {
			continue
		}
		mappedInSections[section.Key] = section
		partialIdx, hasDuplicates := findSectionByKey(partialUpdate.Sections, section.Key)
		if partialIdx == -1 {
			outConfig.Sections = append(outConfig.Sections, section)
			continue
		}
		if hasDuplicates {
			outConfig.ValidationErrors = append(outConfig.ValidationErrors,
				messages.NewDuplicateSectionError(section.Key))
			v.hasValidationErrors = true
		}
		partialSection := partialUpdate.Sections[partialIdx]
		if partialSection.Remove {
			continue
		}
		outSection := &Section{}
		v.mergePartialUpdate(partialSection, section, outSection)
		outConfig.Sections = append(outConfig.Sections, outSection)
	}
	// Append any new sections
	for _, section := range partialUpdate.Sections {
		if section.Key == "" {
			if section.Rename == "" {
				outConfig.ValidationErrors = append(outConfig.ValidationErrors,
					messages.NewMissingRenameKeyAppendError())
				v.hasValidationErrors = true
				continue
			}
			err := v.validateSectionKey(section.Rename)
			if err != nil {
				section.ValidationErrors = append(section.ValidationErrors, err)
			}
			section.Key = section.Rename
			foundIndices, _ := findSectionByKey(outConfig.Sections, section.Key)
			if foundIndices != -1 {
				outConfig.ValidationErrors = append(outConfig.ValidationErrors,
					messages.NewDuplicateSectionError(section.Key))
				v.hasValidationErrors = true
			} else {
				outConfig.Sections = append(outConfig.Sections, section)
			}
		}
	}
}

func (v *Merge) validateSectionKey(key string) *validation_errors.ValidationError {
	if v.sectionKeyRegex != nil && !v.sectionKeyRegex.MatchString(key) {
		v.hasValidationErrors = true
		return messages.NewInvalidSectionKeyError(key)
	}
	return nil
}
