/*
 * messages.go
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
package messages

import (
	"fmt"
	"strconv"
	"strings"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
	"github.com/rstudio/rstudio-pro/src/go/admin_ui/values/validation_errors"
)

func NewValidationError(errorType validation_errors.ErrorType, message string) *validation_errors.ValidationError {
	return &validation_errors.ValidationError{
		Level:   validation_errors.ErrorLevel(validation_errors.Error),
		Type:    errorType,
		Message: message,
	}
}

func NewValidationWarning(errorType validation_errors.ErrorType, message string) *validation_errors.ValidationError {
	return &validation_errors.ValidationError{
		Level:   validation_errors.ErrorLevel(validation_errors.Warning),
		Type:    errorType,
		Message: message,
	}
}

func NewValidationInfo(errorType validation_errors.ErrorType, message string) *validation_errors.ValidationError {
	return &validation_errors.ValidationError{
		Level:   validation_errors.ErrorLevel(validation_errors.Info),
		Type:    errorType,
		Message: message,
	}
}

func NewUnrecognizedKeyWarning(key_type string, key string) *validation_errors.ValidationError {
	return NewValidationWarning(
		validation_errors.ErrorType(validation_errors.UnrecognizedKey),
		"Unrecognized "+key_type+" '"+key+"'.")
}

func NewDuplicateFieldError(key string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.DuplicateKey),
		"Duplicate field \""+key+"\". Remove the field to resolve.")
}

func NewExistingDuplicateFieldWarning(key string) *validation_errors.ValidationError {
	return NewValidationWarning(
		validation_errors.ErrorType(validation_errors.DuplicateKey),
		"Current configuration has a duplicate field \""+key+"\". Duplicate will be removed from the configuration by the next save.")
}

func NewDuplicateSectionError(key string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.DuplicateKey),
		"Duplicate section \""+key+"\". Section name must be unique. Choose a different name or remove the duplicate section.")
}

func NewInvalidSectionKeyError(key string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.InvalidKey),
		"Invalid key.")
}

func NewExistingDuplicateSectionWarning(key string) *validation_errors.ValidationError {
	return NewValidationWarning(
		validation_errors.ErrorType(validation_errors.DuplicateKey),
		"Current configuration has a duplicate section \""+key+"\". Duplicate will be removed from the configuration by the next save.")
}

func NewMissingRenameKeyAppendError() *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Any),
		"Section name must not be empty.")
}

func NewVersionMismatchError(fieldName string, keyType string, expectedVersion string, actualVersion string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.VersionMismatch),
		"Version mismatch for "+keyType+" '"+fieldName+"'. Expected "+expectedVersion+", got "+actualVersion+".")
}

func NewInvalidFieldError(value string, errorType validation_errors.ErrorType, message string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(errorType),
		"\""+value+"\" is invalid. "+message)
}

func NewInvalidFieldTypeError(value string, expectedType string) *validation_errors.ValidationError {
	return NewInvalidFieldError(
		value,
		validation_errors.ErrorType(validation_errors.InvalidType),
		"Expected "+expectedType+" value.",
	)
}

func NewConstraintError(message string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Constraint), message)
}

func NewRequiredFieldError(fieldName string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Constraint),
		"Field '"+fieldName+"' is required.")
}

func NewSectionsConstraintInvalidPathError(path string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Constraint),
		"Invalid path for sections constraint: "+path)
}

func NewSectionsConstraintEmptyKeysError(value string, parentSectionName string) *validation_errors.ValidationError {
	return NewInvalidFieldError(
		value,
		validation_errors.ErrorType(validation_errors.Constraint),
		"Add at least one "+parentSectionName+" to define a valid option.",
	)
}

func NewListConstraintError(value string, expected []string) *validation_errors.ValidationError {
	expectedList := []string{}
	for _, v := range expected {
		expectedList = append(expectedList, fmt.Sprintf("\"%s\"", v))
	}
	return NewInvalidFieldError(
		value,
		validation_errors.ErrorType(validation_errors.Constraint),
		"Expected one of: "+strings.Join(expectedList, ", ")+".",
	)
}

func NewRangeConstraintError(value string, constraint schema.RangeConstraint) *validation_errors.ValidationError {
	message := ""
	if constraint.Min != nil {
		message += "Value must be greater than or equal to " + strconv.FormatFloat(*constraint.Min, 'f', -1, 64)
	} else if constraint.ExclusiveMin != nil {
		message += "Value must be greater than " + strconv.FormatFloat(*constraint.ExclusiveMin, 'f', -1, 64)
	}
	if constraint.Max != nil {
		if constraint.Min != nil || constraint.ExclusiveMin != nil {
			message += " and "
		} else {
			message += "Value must be "
		}
		message += "less than or equal to " + strconv.FormatFloat(*constraint.Max, 'f', -1, 64)
	} else if constraint.ExclusiveMax != nil {
		if constraint.Min != nil || constraint.ExclusiveMin != nil {
			message += " and "
		} else {
			message += "Value must be "
		}
		message += "less than " + strconv.FormatFloat(*constraint.ExclusiveMax, 'f', -1, 64)
	}
	message += "."
	return NewInvalidFieldError(
		value,
		validation_errors.ErrorType(validation_errors.Constraint),
		message)
}

func NewPatternConstraintError(value string, message string) *validation_errors.ValidationError {
	return NewInvalidFieldError(
		value,
		validation_errors.ErrorType(validation_errors.Constraint),
		message,
	)
}

func NewValidationErrorFromError(err error) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Any), err.Error())
}
