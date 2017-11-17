/*
 * ActivationResult.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef ACTIVATION_RESULT_HPP
#define ACTIVATION_RESULT_HPP

#include "ActivationOptions.hpp"

namespace rstudio {
namespace activation {

// ********************************************************************************************
// OUTPUT MODES, ERROR/SUCCESS REPORTING
//
// License-manager has two output modes; if stderr is a terminal, then unstructured
// TEXT is used otherwise output is JSON.
//
// The default can be changed with --output=text or --output=json.
//
// Use getOutputFormat() to get the active mode.
//
// For JSON, valid JSON is output to stdout for both success and failure.
//
// Minimal success output is: {"result": 0}. For failure, a non-zero "result" is used; mapping
// to values in the LicenseError enum defined in core.
//
// Additional information is also allowed in the output JSON for both success and failure.
//
// Non-fatal errors should be output via reportError() and will go to stderr or LOG_* depending
// on if stderr is a terminal.
//
// Fatal errors are output with reportFailed(). This should only be invoked once, and the
// program must exit with EXIT_FAILURE afterwards.
//
// Success is output either with reportSuccess(), or via custom JSON (including "result": 0) if
// a method has additional output (such as "verify" and "status").
//
// SPECIAL CASES
//
// The global "status" command is hardcoded to TEXT mode, but individual activation
// contexts can output JSON or TEXT status via these:
//
// Local (Product Key)    : status-offline
// Remote (License Server): status-remote
// File License           : status-file
//
// The "verify" and "acquire-license" commands sign their JSON output, and only these should
// be trusted to validate permission to run the application.
// ********************************************************************************************

OutputFormat getOutputFormat();

bool emitSignedJson(const core::json::Object& json);
void emitJson(const core::json::Object& json);

// Reports an error. May be called multiple times.
// Writes to stderr if running in a terminal, otherwise does LOG_ERROR.
void reportError(const std::string& action,
                 core::activation::LicError licError,
                 const std::string& message);

// Command was unsuccessful; call this once before exiting to report final result.
int reportFailed(const std::string& action,
                 core::activation::LicError licError,
                 const std::string& message);

// Command was successful; call once before exiting, or include {"status": 0} in JSON.
int reportSuccess();

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_RESULT_HPP
