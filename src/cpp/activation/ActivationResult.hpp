/*
 * ActivationResult.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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
