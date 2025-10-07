/*
 * validation_errors.go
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
package validation_errors

/* The types defined here are mirrored in the C++ Admin UI code. If changed here,
 * they must be changed there as well. See src/cpp/server/admin_ui/ValidationErrors.hpp
 */

type ErrorLevel string

var (
	Error   ErrorLevel = "error"
	Warning ErrorLevel = "warning"
	Info    ErrorLevel = "info"
)

type ErrorType string

var (
	Any              ErrorType = "any"
	VersionMismatch  ErrorType = "version_mismatch"
	Constraint       ErrorType = "constraint"
	UnrecognizedKey  ErrorType = "unrecognized_key"
	DuplicateKey     ErrorType = "duplicate_key"
	InvalidType      ErrorType = "invalid_type"
	InvalidKey       ErrorType = "invalid_key"
	LauncherGeneric  ErrorType = "launcher_generic"
	LauncherLoad     ErrorType = "launcher_load"
	LauncherValidate ErrorType = "launcher_validate"
	LauncherSave     ErrorType = "launcher_save"
)

type ValidationError struct {
	Level   ErrorLevel `json:"level"`
	Type    ErrorType  `json:"type"`
	Message string     `json:"message"`
}
