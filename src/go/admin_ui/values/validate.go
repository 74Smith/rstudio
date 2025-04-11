/*
 * validate.go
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
	"errors"
	"fmt"
	"slices"
	"strings"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/messages"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values/validation_errors"
)

type Validate struct {
	hasValidationErrors bool
	rootConfig          *Section
	rootSchema          *schema.SectionSchema
}

// ValidateUpdate processes an update to a configuration section. It takes the raw update data,
// the current configuration section, and a schema for the section.
//
// The function performs these steps:
// 1. Unmarshal the raw update data into a partial configuration section
// 2. Merge the partial update with the current configuration
// 3. Validate the merged configuration against the provided schema
//
// The validation logic will coerce the configuration to the schema-ordering of fields and sections.
// Multi-valued sections will retain their ordering (existing sections first, followed by new sections in the update).
//
// Parameters:
//   - update: JSON-encoded byte slice containing the fields to update
//   - config: Pointer to the current Section configuration
//   - configSchema: Pointer to the schema defining valid values for the section
//
// Returns:
//   - A pointer to a new Section object that has been validated and coerced to the schema
//   - This object may contain validation errors in Fields and Sections
//   - An error object
//
// If the update cannot be unmarshaled, it returns nil for the Section and
// An error object with a message indicating the failure.
func ValidateUpdate(update []byte, config *Section, configSchema *schema.SectionSchema) (*Section, error) {
	partialUpdate := &Section{}
	err := json.Unmarshal(update, partialUpdate)
	if err != nil {
		return nil, errors.New(fmt.Sprintf("Unable to parse request body: %v", err))
	}
	outConfig, hasValidationErrors := MergeUpdate(partialUpdate, config)
	outConfig, err = ValidateConfig(outConfig, configSchema)

	if hasValidationErrors || err != nil {
		return outConfig, errors.New("Validation failed")
	}

	return outConfig, nil
}

// ValidateConfig validates a configuration section against a schema and returns the validated configuration
// along with a map of error types that occurred during validation.
//
// The validation logic will coerce the configuration to the schema-ordering of fields and sections.
// Multi-valued sections will retain their original ordering.
//
// Parameters:
//   - config: The source configuration section to be validated
//   - configSchema: The schema to validate against
//
// Returns:
//   - A pointer to a new Section object that has been validated and coerced to the schema
//   - A map where keys are error types encountered during validation and values are true
//
// The function creates a new validation context and validates the entire configuration tree
// recursively, collecting any validation errors along the way.
func ValidateConfig(config *Section, configSchema *schema.SectionSchema) (*Section, error) {
	outConfig := &Section{}
	v := &Validate{
		hasValidationErrors: false,
		rootConfig:          config,
		rootSchema:          configSchema,
	}
	v.validate(config, outConfig, configSchema)
	if v.hasValidationErrors {
		return outConfig, errors.New("Validation failed")
	}
	return outConfig, nil
}

func (v *Validate) validate(config *Section, outConfig *Section, configSchema *schema.SectionSchema) {
	outConfig.Key = config.Key

	// Used to catch duplicates and keys that are not in the schema
	configFieldsMap := make(map[string]*Field)
	for _, field := range config.Fields {
		if _, ok := configFieldsMap[field.Key]; ok {
			// duplicates caught here will always be from the existing/input config
			outConfig.ValidationErrors = append(outConfig.ValidationErrors,
				messages.NewExistingDuplicateFieldWarning(field.Key))
		}
		configFieldsMap[field.Key] = field
	}

	for _, schemaField := range configSchema.Fields {
		if field, ok := configFieldsMap[schemaField.Name]; ok {
			delete(configFieldsMap, schemaField.Name)
			if field.FieldValue.Type() != schemaField.ValueType {
				if schemaField.ValueType == schema.BoolType {
					field.ValidationErrors = append(field.ValidationErrors,
						messages.NewValidationError(
							validation_errors.ErrorType(validation_errors.InvalidType),
							"Current value \""+field.FieldValue.String()+"\" is invalid. Click the toggle to select a valid value."))
				} else {
					field.ValidationErrors = append(field.ValidationErrors,
						messages.NewInvalidFieldTypeError(field.FieldValue.String(), schemaField.ValueType.String()))
				}
				v.hasValidationErrors = true
			}
			if schemaField.Constraints != nil {
				v.validateConstraints(field, schemaField.Constraints)
			}
			outConfig.Fields = append(outConfig.Fields, field)
		} else {
			if schemaField.Constraints != nil && schemaField.Constraints.IsRequired() {
				outConfig.ValidationErrors = append(outConfig.ValidationErrors,
					messages.NewRequiredFieldError(schemaField.Name))
				v.hasValidationErrors = true
			}
		}
	}

	// If we have any fields still in this map, it means they are not in the schema
	for _, field := range configFieldsMap {
		outConfig.ValidationErrors = append(outConfig.ValidationErrors,
			messages.NewUnrecognizedKeyWarning("field", field.Key))
	}

	// Used to catch duplicates and keys that are not in the schema
	sectionsMap := make(map[string]*Section)
	for _, section := range config.Sections {
		if _, ok := sectionsMap[section.Key]; ok {
			// duplicates caught here will always be from the existing/input config
			outConfig.ValidationErrors = append(outConfig.ValidationErrors,
				messages.NewExistingDuplicateSectionWarning(section.Key))
		}
		sectionsMap[section.Key] = section
	}

	for _, schemaSection := range configSchema.Sections {
		// When we see a multi-valued section, we can just collect the
		// rest of the unprocessed sections and add them to the output
		if schemaSection.MultiValued {
			for _, section := range config.Sections {
				if _, ok := sectionsMap[section.Key]; ok {
					delete(sectionsMap, section.Key)
					outSection := &Section{
						ValidationErrors: section.ValidationErrors,
						Version:          section.Version,
						oldKey:           section.oldKey,
					}
					v.validate(section, outSection, &schemaSection)
					outConfig.Sections = append(outConfig.Sections, outSection)
				}
			}
		} else if section, ok := sectionsMap[schemaSection.Key]; ok {
			delete(sectionsMap, schemaSection.Key)
			outSection := &Section{
				ValidationErrors: section.ValidationErrors,
				Version:          section.Version,
				oldKey:           section.oldKey,
			}
			v.validate(section, outSection, &schemaSection)
			outConfig.Sections = append(outConfig.Sections, outSection)
		}
	}

	for _, section := range sectionsMap {
		outConfig.ValidationErrors = append(outConfig.ValidationErrors,
			messages.NewUnrecognizedKeyWarning("section", section.Key))
	}
}

func (v *Validate) validateConstraints(field *Field, fieldConstraint schema.ConstraintsSchema) {
	switch fieldConstraint.GetType() {
	case schema.ListConstraintType:
		v.validateListConstraint(field, fieldConstraint.(schema.ListConstraint))
	case schema.RangeConstraintType:
		v.validateRangeConstraint(field, fieldConstraint.(schema.RangeConstraint))
	case schema.SectionsConstraintType:
		v.validateSectionsConstraint(field, fieldConstraint.(schema.SectionsConstraint))
	case schema.PatternConstraintType:
		v.validatePatternConstraint(field, fieldConstraint.(schema.PatternConstraint))
	}
}

func (v *Validate) extractChildSectionKeysFromPath(path []string, section *Section) []string {
	if len(path) > 0 && path[0] != section.Key {
		return nil
	}

	if len(path) == 1 {
		if section.Key != path[0] {
			return nil
		}

		keys := make([]string, 0)
		for _, childSection := range section.Sections {
			keys = append(keys, childSection.Key)
		}
		return keys
	} else {
		for _, childSection := range section.Sections {
			keys := v.extractChildSectionKeysFromPath(path[1:], childSection)
			if keys != nil {
				return keys
			}
		}
	}
	return nil
}

func (v *Validate) extractMultiValuedSectionNameFromPath(path []string, sectionSchema *schema.SectionSchema) *string {
	if len(path) == 0 && path[0] != sectionSchema.Key {
		return nil
	}

	if len(path) == 1 {
		if path[0] != sectionSchema.Key {
			return nil
		}
		for _, childSection := range sectionSchema.Sections {
			if childSection.MultiValued {
				return &childSection.Name
			}
		}
		return nil
	}

	for _, childSection := range sectionSchema.Sections {
		name := v.extractMultiValuedSectionNameFromPath(path[1:], &childSection)
		if name != nil {
			return name
		}
	}
	return nil
}

func (v *Validate) validateSectionsConstraint(field *Field, constraint schema.SectionsConstraint) {
	sectionKeysPath := strings.Split(constraint.Key, ".")
	sectionKeys := v.extractChildSectionKeysFromPath(sectionKeysPath, v.rootConfig)
	multiValueSectionName := v.extractMultiValuedSectionNameFromPath(sectionKeysPath, v.rootSchema)
	if sectionKeys == nil {
		field.ValidationErrors = append(field.ValidationErrors,
			messages.NewSectionsConstraintInvalidPathError(constraint.Key))
		v.hasValidationErrors = true
	} else if len(sectionKeys) == 0 {
		v.hasValidationErrors = true
		if multiValueSectionName != nil {
			field.ValidationErrors = append(field.ValidationErrors,
				messages.NewSectionsConstraintEmptyKeysError(field.FieldValue.String(), *multiValueSectionName))
		} else {
			field.ValidationErrors = append(field.ValidationErrors,
				messages.NewSectionsConstraintInvalidPathError(constraint.Key))
		}
	} else {
		fieldsToCheck := []string{}
		if field.FieldValue.Type() == schema.StringListType {
			fieldsToCheck = field.FieldValue.(schema.StringListValue).Value
		} else {
			fieldsToCheck = []string{field.FieldValue.String()}
		}
		for _, fieldValue := range fieldsToCheck {
			idx := slices.IndexFunc(sectionKeys, func(key string) bool {
				return key == fieldValue
			})
			if idx == -1 {
				field.ValidationErrors = append(field.ValidationErrors,
					messages.NewListConstraintError(fieldValue, sectionKeys))
				v.hasValidationErrors = true
			}
		}
	}
}

func (v *Validate) validateListConstraint(field *Field, constraint schema.ListConstraint) {
	keysMap := make(map[string]bool)
	for _, key := range constraint.Values {
		keysMap[key] = true
	}
	value := field.FieldValue.String()
	if _, ok := keysMap[value]; !ok {
		errorKeys := []string{}
		for _, key := range constraint.Values {
			errorKeys = append(errorKeys, "\""+key+"\"")
		}
		field.ValidationErrors = append(field.ValidationErrors,
			messages.NewListConstraintError(value, constraint.Values))
		v.hasValidationErrors = true
	}
}

func (v *Validate) validateRangeConstraint(field *Field, constraint schema.RangeConstraint) {
	// Early return if the field value is not a float
	// We don't add a validation error here since either the type is invalid or the constraint is invalid,
	// which will be caught by other validations
	if field.FieldValue.Type() != schema.FloatType {
		return
	}

	value := field.FieldValue.(schema.FloatValue).Value
	hasError := false
	if constraint.Min != nil && value < *constraint.Min {
		hasError = true
	} else if constraint.ExclusiveMin != nil && value <= *constraint.ExclusiveMin {
		hasError = true
	}
	if constraint.Max != nil && (value > *constraint.Max || hasError) {
		hasError = true
	} else if constraint.ExclusiveMax != nil && (value >= *constraint.ExclusiveMax || hasError) {
		hasError = true
	}

	if hasError {
		field.ValidationErrors = append(field.ValidationErrors,
			messages.NewRangeConstraintError(field.FieldValue.String(), constraint))
		v.hasValidationErrors = true
	}
}

func (v *Validate) validatePatternConstraint(field *Field, constraint schema.PatternConstraint) {
	if field.FieldValue.Type() == schema.StringListType {
		for _, value := range field.FieldValue.(schema.StringListValue).Value {
			if !constraint.Pattern.Regexp.MatchString(value) {
				field.ValidationErrors = append(field.ValidationErrors,
					messages.NewPatternConstraintError(value, constraint.Pattern.Error))
				v.hasValidationErrors = true
				break
			}
		}
	} else {
		value := field.FieldValue.String()
		if !constraint.Pattern.Regexp.MatchString(value) {
			field.ValidationErrors = append(field.ValidationErrors,
				messages.NewPatternConstraintError(value, constraint.Pattern.Error))
			v.hasValidationErrors = true
		}
	}
}

// findSectionByKey searches for a section with the specified key in the given slice of Sections.
// It returns the index of the first matching section and a boolean indicating whether duplicates exist.
//
// Parameters:
//   - sections: A slice of Section pointers to search through
//   - key: The key to search for
//
// Returns:
//   - int: The index of the first section with matching key, or -1 if not found
//   - bool: true if multiple sections have the same key (indicating duplicates), false otherwise
func findSectionByKey(sections []*Section, key string) (int, bool) {
	foundIndices := make([]int, 0)
	for i, section := range sections {
		if section.Key == key {
			foundIndices = append(foundIndices, i)
		}
	}
	if len(foundIndices) == 0 {
		return -1, false
	}
	hasDuplicates := len(foundIndices) > 1
	return foundIndices[0], hasDuplicates
}
