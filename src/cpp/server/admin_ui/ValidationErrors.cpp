/*
 * ValidationErrors.cpp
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

#include "ValidationErrors.hpp"
#include <core/Log.hpp>
#include <shared_core/json/Json.hpp>

using namespace rstudio::core;

namespace rstudio::server::admin_ui::validation {

const boost::system::error_category& validationErrorsCategory()
{
   static ValidationErrorsCategory instance;
   return instance;
}

const char* ValidationErrorsCategory::name() const noexcept
{
   return "ValidationErrorsCategory";
}

std::string ValidationErrorsCategory::message(int ev) const
{
   switch (static_cast<errc::errc_t>(ev))
   {
   case errc::Any:
      return "Generic validation error";
   case errc::VersionMismatch:
      return "Configuration version mismatch";
   case errc::Constraint:
      return "Field constraint violation";
   case errc::UnrecognizedKey:
      return "Unrecognized key in configuration object";
   case errc::DuplicateKey:
      return "Duplicate key in configuration object";
   case errc::InvalidType:
      return "Invalid type for field value";
   case errc::InvalidKey:
      return "Invalid section key";
   default:
      return "Unknown validation error type";
   }
}

Error validationParseError(const ErrorLocation& loc, const std::string& message)
{
   auto error = Error(errc::Any, loc);
   if (!message.empty())
      error.addProperty("message", message);
   return error;
}

Result<ValidationError> parseValidationError(const ErrorLocation& loc, json::Value& val)
{
   if (!val.isObject())
      return Unexpected(validationParseError(
          ERROR_LOCATION,
          "Expected validation error to be a JSON object. Instead got " +
              val.write()));

   json::Object obj = val.getObject();

   // level
   if (!obj.hasMember("level"))
      return Unexpected(validationParseError(ERROR_LOCATION, "Validation error is missing 'level' member"));
   if (!obj["level"].isString())
      return Unexpected(validationParseError(
          ERROR_LOCATION,
          "Validation error 'level' member is not a string. Instead got " +
              obj["level"].write()));
   std::string levelStr = obj["level"].getString();
   ValidationErrorLevel level;
   if (levelStr == "error")
      level = ValidationErrorLevel::Error;
   else if (levelStr == "warning")
      level = ValidationErrorLevel::Warning;
   else if (levelStr == "info")
      level = ValidationErrorLevel::Info;
   else
      return Unexpected(validationParseError(
                   ERROR_LOCATION,
                   "Validation error 'level' member has unrecognized value '" +
                       levelStr + "'"));

   // type
   if (!obj.hasMember("type"))
      return Unexpected(validationParseError(ERROR_LOCATION, "Validation error is missing 'type' member"));
   if (!obj["type"].isString())
      return Unexpected(validationParseError(
          ERROR_LOCATION,
          "Validation error 'type' member is not a string. Instead got " +
              obj["type"].write()));
   std::string typeStr = obj["type"].getString();
   errc::errc_t type;
   if (typeStr == "version_mismatch")
      type = errc::VersionMismatch;
   else if (typeStr == "constraint")
      type = errc::Constraint;
   else if (typeStr == "unrecognized_key")
      type = errc::UnrecognizedKey;
   else if (typeStr == "duplicate_key")
      type = errc::DuplicateKey;
   else if (typeStr == "invalid_type")
      type = errc::InvalidType;
   else if (typeStr == "invalid_key")
      type = errc::InvalidKey;
   else
      return Unexpected(validationParseError(
                   ERROR_LOCATION,
                   "Validation error 'type' member has unrecognized value '" +
                       typeStr + "'"));

   // message
   if (!obj.hasMember("message"))
      return Unexpected(validationParseError(ERROR_LOCATION, "Validation error is missing 'message' member"));
   if (!obj["message"].isString())
      return Unexpected(validationParseError(
          ERROR_LOCATION,
          "Validation error 'message' member is not a string. Instead got " +
              obj["message"].write()));
   std::string message = obj["message"].getString();
   auto error = Error(type, loc);
   if (!message.empty())
      error.addProperty("message", message);
   return ValidationError{level, error};
}

void logValidationError(const ValidationError& validationError, const std::string& context)
{
   std::string message = context.empty() ? validationError.error.getSummary()
                                         : context + ": " + validationError.error.getSummary();

   switch (validationError.level)
   {
   case ValidationErrorLevel::Error:
      if (context.empty())
         LOG_ERROR(validationError.error);
      else
         LOG_ERROR_MESSAGE(message);
      break;
   case ValidationErrorLevel::Warning:
      LOG_WARNING_MESSAGE(message);
      break;
   case ValidationErrorLevel::Info:
      LOG_INFO_MESSAGE(message);
      break;
   }
}

} // namespace rstudio::server::admin_ui::validation
