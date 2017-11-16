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

OutputFormat getOutputFormat();

bool emitSignedJson(const core::json::Object& json);
void emitJson(const core::json::Object& json);

// Report an error; HR is an RStudio LICENSE_* HRESULT, not a LimeLM value.
// Writes to stderr if running in a terminal, otherwise does LOG_ERROR
void reportError(const std::string& action, HRESULT hr, const std::string& message);

// Command was unsuccessful; call this just before exiting to report final result.
int reportFailed(const std::string& action, HRESULT hr, const std::string& message);

// Command was successful; call just before exiting.
int reportSuccess();

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_RESULT_HPP
