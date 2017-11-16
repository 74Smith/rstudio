/*
 * ActivationResult.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#include <iostream>
#include <core/system/System.hpp>
#include <core/activation/LicenseError.hpp>
#include <boost/format.hpp>
#include <core/json/Json.hpp>
#include <core/activation/ActivationMessage.hpp>
#include "ActivationResult.hpp"
#include "ActivationOptions.hpp"


namespace rstudio {
namespace activation {

namespace {

OutputFormat getOutputFormat()
{
   OutputFormat format = options().outputFormat();
   if (format == OutputFormat::AUTO)
   {
      format = core::system::stderrIsTerminal() ? OutputFormat::TEXT : OutputFormat::JSON;
   }
   return format;
}

} // anonymous namespace

bool emitSignedJson(const core::json::Object& json)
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
      std::cerr << "Licensing error: " + error.summary() << std::endl;
      return false;
   }

   // write the message signature and message; use "\n" instead of std::endl
   // to prevent line-by-line flushing
   std::cout << signature << "\n";
   std::cout << message << "\n";
   std::cout.flush();
   return true;
}

void emitJson(const core::json::Object& json)
{
   std::ostringstream ostr;
   core::json::write(json, ostr);
   std::cout << ostr.str() << "\n";
}

int reportError(const std::string& action, HRESULT hr, const std::string& message)
{
   boost::format fmt("Error %1%: (%2%): %3%");
   std::string msg = boost::str(fmt % action % hr % message);
   if (core::system::stderrIsTerminal())
   {
      std::cerr << msg << std::endl;
   }
   else
   {
      LOG_ERROR_MESSAGE(msg);
   }
   return EXIT_FAILURE;
}

int reportFailed(const std::string& action, HRESULT hr, const std::string& message)
{
   OutputFormat format = getOutputFormat();
   if (format == OutputFormat::TEXT)
   {
      return reportError(action, hr, message);
   }
   else if (format == OutputFormat::JSON)
   {
      core::json::Object statusJson;
      statusJson["result"] = hr;
      statusJson["action"] = action;
      statusJson["message"] = message;
      emitJson(statusJson);
   }
   return EXIT_FAILURE;
}

int reportSuccess()
{
   OutputFormat format = getOutputFormat();
   if (format == OutputFormat::JSON)
   {
      core::json::Object statusJson;
      statusJson["result"] = LICENSE_OK;
      emitJson(statusJson);
   }
   return EXIT_SUCCESS;
}

} // namespace activation
} // namespace rstudio
