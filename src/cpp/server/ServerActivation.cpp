/*
 * ServerActivation.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ServerActivation.hpp"

#include <core/Error.hpp>
#include <core/Thread.hpp>
#include <core/DateTime.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/system/Process.hpp>
#include <core/system/ShellUtils.hpp>

#include <server/ServerScheduler.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "activation/ActivationMessage.hpp"

// TODO: review lm example code for other details
// TODO: should we call UseTrial inline as well
// TODO: consider status going on stdout (with --silent flag)
// TODO: ensure all output is either error or status

// TODO: client endpoint
// TODO: client UI
// TODO: documentation (for users and for shiny)

using namespace core;

namespace server {
namespace activation {
  
namespace {

// status from the license manager which we'll serve to the client on demend
thread::ThreadsafeValue<json::Object> s_licenseStatusJson;

void parseLicenseStatus(const std::string& output, json::Object* pStatusJson)
{
   // read the first line (that's the signature)
   std::istringstream istr(output);
   std::string signature;
   std::getline(istr, signature);

   // read the next line (that's the message)
   std::string message;
   std::getline(istr, message);

   // verify the signature
   std::string computedSignature;
   Error error = ::activation::sig(message, &computedSignature);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }
   if (signature != computedSignature)
   {
      LOG_ERROR_MESSAGE("Error parsing license status");
      return;
   }

   // parse the json and verify the timestamp
   json::Value statusJson;
   if (json::parse(message, &statusJson))
   {
      if (json::isType<json::Object>(statusJson))
      {
         // read the timestamp
         double ts;
         Error error = json::readObject(statusJson.get_obj(), "ts", &ts);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }

         // verify the proximity of the timestamp
         double proximity = std::abs(date_time::millisecondsSinceEpoch() - ts);
         if (proximity > 100)
         {
            LOG_ERROR_MESSAGE("Invalid timestamp for license verification");
            return;
         }

         // provide the json to the caller
         *pStatusJson = statusJson.get_obj();
      }
   }
}


// update the license status
bool updateLicenseStatus()
{
   // set status to expired until proven otherwise
   json::Object licenseStatusJson;
   licenseStatusJson["status"] = "expired";

   // build command
   FilePath licenseManagerPath = getServerPathOption(kServerLicenseManagerPath);
   core::shell_utils::ShellCommand cmd(licenseManagerPath);
   std::string proxy = getServerStringOption(kServerLicenseManagerProxy);
   if (!proxy.empty())
      cmd << "--proxy" << proxy;
   cmd << "verify";

   // execute command
   core::system::ProcessResult result;
   Error error = core::system::runCommand(cmd,
                                          "",
                                          core::system::ProcessOptions(),
                                          &result);
   if (error)
   {
      LOG_ERROR(error);
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Error running license manager: " + result.stdErr);
   }
   else
   {
      parseLicenseStatus(result.stdOut, &licenseStatusJson);
   }

   // update status
   s_licenseStatusJson.set(licenseStatusJson);

   // for scheduler to indicate that we want to get called again
   return true;
}


// check whether we should prevent product usage
bool preventProductUsage()
{
   // check status
   std::string status;
   Error error = json::readObject(s_licenseStatusJson.get(),
                                  "status", &status);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // ensure we're either activated or evaluating
   return status != "activated" && status != "evaluation";
}


} // anonymous namespace

bool expirationFilter(const core::http::Request& request,
                      core::http::Response* pResponse)
{
   if (preventProductUsage())
   {
      pResponse->setMovedTemporarily(request, "/expired.htm");
      return false;
   }
   else
   {
      return true;
   }
}

Error initialize()
{
   // update license status
   updateLicenseStatus();

   // schedule periodic additional updates
   scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
      new PeriodicCommand(boost::posix_time::hours(12),
                          updateLicenseStatus,
                          false)));

   // register client endpoint for checking status



   return Success();
}

} // namespace activation
} // namespace server

