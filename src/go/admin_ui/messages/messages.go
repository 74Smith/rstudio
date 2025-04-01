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
	"strconv"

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

func NewDuplicateKeyError(key_type string, key string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.DuplicateKey),
		"Duplicate "+key_type+" '"+key+"'.")
}

func NewMissingRenameKeyAppendError() *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Any),
		"To add a new section, the 'rename' key must be specified.")
}

func NewVersionMismatchError(fieldName string, expectedVersion string, actualVersion string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.VersionMismatch),
		"Version mismatch for field '"+fieldName+"'. Expected "+expectedVersion+", got "+actualVersion+".")
}

func NewInvalidFieldTypeError(fieldKey string, expectedType string, actualType string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.InvalidType),
		"Field '"+fieldKey+"' has invalid type. Expected '"+expectedType+"', got '"+actualType+"'.")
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

func NewSectionsConstraintError(fieldName string, expected string, actual string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Constraint),
		"Invalid value for field '"+fieldName+"'. Expected one of: ["+expected+"], got '"+actual+"'.")
}

func NewListConstraintError(fieldName string, expected string, actual string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Constraint),
		"Invalid value for field '"+fieldName+"'. Expected one of: ["+expected+"], got '"+actual+"'.")
}

func NewValidationErrorFromError(err error) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Any), err.Error())
}

func NewRangeConstraintError(fieldName string, constraint schema.RangeConstraint) *validation_errors.ValidationError {
	message := "Invalid value for field '" + fieldName + "'."
	if constraint.Min != nil {
		message += " Value must be greater than or equal to " + strconv.FormatFloat(*constraint.Min, 'f', -1, 64)
	} else if constraint.ExclusiveMin != nil {
		message += " Value must be greater than " + strconv.FormatFloat(*constraint.ExclusiveMin, 'f', -1, 64)
	}
	if constraint.Max != nil {
		if constraint.Min != nil || constraint.ExclusiveMin != nil {
			message += " and "
		} else {
			message += " Value must be "
		}
		message += "less than or equal to " + strconv.FormatFloat(*constraint.Max, 'f', -1, 64)
	} else if constraint.ExclusiveMax != nil {
		if constraint.Min != nil || constraint.ExclusiveMin != nil {
			message += " and "
		} else {
			message += " Value must be "
		}
		message += "less than " + strconv.FormatFloat(*constraint.ExclusiveMax, 'f', -1, 64)
	}
	message += "."
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Constraint), message)
}

func NewPatternConstraintError(fieldName string, pattern string) *validation_errors.ValidationError {
	return NewValidationError(
		validation_errors.ErrorType(validation_errors.Constraint),
		"Invalid value for field '"+fieldName+"'. Value must match pattern '"+pattern+"'.")
}
