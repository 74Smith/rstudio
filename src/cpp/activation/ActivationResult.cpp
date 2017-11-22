/*
 * ActivationResult.cpp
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

#include <iostream>
#include <core/system/System.hpp>
#include <core/activation/LicenseError.hpp>
#include <boost/format.hpp>
#include <core/json/Json.hpp>
#include <core/activation/ActivationMessage.hpp>
#include "ActivationResult.hpp"

namespace rstudio {
namespace activation {

Result& result()
{
   static Result instance;
   return instance;
}

OutputFormat Result::getOutputFormat()
{
   OutputFormat format = options().outputFormat();
   if (format == OutputFormat::AUTO)
   {
      format = core::system::stderrIsTerminal() ? OutputFormat::TEXT : OutputFormat::JSON;
   }
   return format;
}

void Result::reportError(const std::string& action,
                 core::activation::LicError licError,
                 const std::string& message) const
{
   boost::format fmt("Error %1%: (%2%): %3%");
   std::string msg = boost::str(fmt % action % static_cast<int>(licError) % message);
   if (core::system::stderrIsTerminal())
   {
      std::cerr << msg << std::endl;
   }
   else
   {
      LOG_ERROR_MESSAGE(msg);
   }
}

void Result::reportError(const std::string& action,
                    core::activation::LicError licError,
                    const core::Error& error) const
{
   if (core::system::stderrIsTerminal())
   {
      boost::format fmt("Error %1%: (%2%): %3%");
      std::string msg = boost::str(fmt % action % static_cast<int>(licError) % error.summary());
      std::cerr << msg << std::endl;
   }
   else
   {
      LOG_ERROR(error);
   }
}

void Result::reportFailed(const std::string& action,
                         core::activation::LicError licError,
                         const std::string& message)
{
   if (hasReported_)
   {
      reportError(action, licError, message);
      return;
   }

   hasReported_ = true;

   OutputFormat format = getOutputFormat();
   if (format == OutputFormat::TEXT)
   {
      reportError(action, licError, message);
   }
   else if (format == OutputFormat::JSON)
   {
      core::json::Object statusJson;
      statusJson["result"] = static_cast<int>(licError);
      statusJson["action"] = action;
      statusJson["message"] = message;
      emitJson(statusJson);
   }
}

void Result::reportFailed(const std::string& action,
                         core::activation::LicError licError,
                         const core::Error& error)
{
   if (hasReported_)
   {
      reportError(action, licError, error);
      return;
   }

   hasReported_ = true;

   OutputFormat format = getOutputFormat();
   if (format == OutputFormat::TEXT)
   {
      reportError(action, licError, error);
   }
   else if (format == OutputFormat::JSON)
   {
      core::json::Object statusJson;
      statusJson["result"] = static_cast<int>(licError);
      statusJson["action"] = action;
      statusJson["message"] = error.summary();
      emitJson(statusJson);
   }
}

void Result::reportSuccess()
{
   if (hasReported_)
   {
      reportError("reportSuccess", core::activation::LicError::OK, "Duplicate success report");
      return;
   }

   hasReported_ = true;
    OutputFormat format = getOutputFormat();
   if (format == OutputFormat::JSON)
   {
      core::json::Object statusJson;
      statusJson["result"] = static_cast<int>(core::activation::LicError::OK);
      emitJson(statusJson);
   }
}

void Result::appendSuccess(core::json::Object* pJsonObject)
{
   if (hasReported_)
   {
      reportError("appendSuccess", core::activation::LicError::OK, "Duplicate success report");
      return;
   }

   hasReported_ = true;
   (*pJsonObject)["result"] = static_cast<int>(core::activation::LicError::OK);
}

bool Result::emitSignedJson(const core::json::Object& json)
{
   // serialize the json into a message
   std::ostringstream ostr;
   core::json::write(json, ostr);
   std::string message = ostr.str();

   // get the message signature
   std::string signature;
   core::Error error = core::activation::sig(message, &signature);
   if (error)
   {
      result().reportError("Licensing error", core::activation::LicError::FAIL, error.summary());
      return false;
   }

   // write the message signature and message; use "\n" instead of std::endl
   // to prevent line-by-line flushing
   std::cout << signature << "\n";
   std::cout << message << "\n";
   std::cout.flush();
   return true;
}

void Result::emitJson(const core::json::Object& json)
{
   std::ostringstream ostr;
   core::json::write(json, ostr);
   std::cout << ostr.str() << "\n";
   std::cout.flush();
}

} // namespace activation
} // namespace rstudio
