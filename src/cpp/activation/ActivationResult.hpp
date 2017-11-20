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
// If stderr is a terminal, then license-manager outputs plain text. Otherwise output is JSON.
//
// Default behavior can be overridden with --output=text or --output=json.
//
// ------------------
//  ERROR REPORTING
// ------------------
//
// Non-fatal/informational errors should be output via reportError() and will go to stderr or
// LOG_* depending on if stderr is a terminal. It is not written as part of the JSON.
//
// Fatal errors are output with reportFailed(). Only the first invocation will generate output;
// additional calls will be passed to reportError() so they don't cause multiple JSON objects
// to be written to stdout.
//
// ------------------
//  SUCCESS REPORTING
// ------------------
//
// Success is output either with reportSuccess(), or by invoking appendSuccess() for methods
// that emit their own JSON output (such as "verify" and "status").
//
// In TEXT mode, reportSuccess() is a no-op. Only the first call to one of appendSuccess() or
// reportSuccess() will do anything, subsequent calls are ignored.
//
// -----------------
//  USAGE PATTERN
// -----------------
//
// Ideally, there should be a single call to one of reportFailed(), reportSuccess(),
// and appendSuccess(), but if that isn't the case, then the first call wins in terms of
// generating output to stdout (whether text or json).
//
// ------------------
//  SPECIAL CASES
// ------------------
//
// The "status" command is hardcoded to TEXT mode, but individual activation contexts can output
// JSON or text status via 'status-offline' or 'status-remote'.
//
// The "verify" and "acquire-license" commands sign their JSON output, and only these should
// be trusted when validating if user has permission to run the application.
//
// ********************************************************************************************

// singleton
class Result;
Result& result();

class Result : boost::noncopyable
{
public:
   // Output success/failure as TEXT or JSON?
   static OutputFormat getOutputFormat();

   // Reports a non-fatal error. May be called multiple times.
   void reportError(const std::string& action,
                    core::activation::LicError licError,
                    const std::string& message) const;

   // Reports a non-fatal core::Error
   void reportError(const std::string& action,
                    core::activation::LicError licError,
                    const core::Error& error) const;

   // Fatal error, unable to perform requested command
   void reportFailed(const std::string& action,
                    core::activation::LicError licError,
                    const std::string& message);

   // Fatal error, unable to perform requested command
   void reportFailed(const std::string& action,
                    core::activation::LicError licError,
                    const core::Error& error);

   // Command performed successfully
   void reportSuccess();

   // Command performed successfully, indicate using existing JSON object
   void appendSuccess(core::json::Object* pJsonObject);

   static bool emitSignedJson(const core::json::Object& json);
   static void emitJson(const core::json::Object& json);

private:
   bool hasReported_ = false;
};

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_RESULT_HPP
