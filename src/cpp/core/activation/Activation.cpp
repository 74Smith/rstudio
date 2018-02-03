/*
 * Activation.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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


#include "ActivationHelpers.hpp"
#include "ActivationRemote.hpp"
#include "ActivationLocal.hpp"

#include <boost/algorithm/string/trim.hpp>
#include <boost/format.hpp>

#include <core/activation/ActivationMessage.hpp>
#include <core/DateTime.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/SafeConvert.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/system/ShellUtils.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace core {
namespace activation {

namespace {

// current license state
thread::ThreadsafeValue<LicenseState> s_licenseState;

bool isWithinGracePeriod(boost::posix_time::ptime expiration, int gracePeriodDays)
{
   using namespace boost::posix_time;
   ptime now = microsec_clock::universal_time();
   if ((now - expiration) < hours(gracePeriodDays * 24))
      return true;
   else
      return false;
}

bool isNearToExpiration(boost::posix_time::ptime expiration, int warningWindowDays, int* pDaysLeft)
{
   using namespace boost::posix_time;
   ptime now = microsec_clock::universal_time();
   boost::posix_time::time_duration timeUntilExpires = expiration - now;
   if (timeUntilExpires < hours(warningWindowDays * 24))
   {
      // ensure fractional days below 1 are reported as 1
      int daysLeft = timeUntilExpires.hours() / 24;
      *pDaysLeft = std::max(daysLeft, 1);
      return true;
   }
   else
   {
      return false;
   }
}

std::string formatDays(int days)
{
   if (days == 1)
      return "1 day";
   else
      return safe_convert::numberToString(days) + " days";
}

core::Error validateSignedMessage(const std::string& output, json::Object* pJsonObject)
{
   // read the first line (that's the signature)
   std::istringstream istr(output);
   std::string signature;
   std::getline(istr, signature);
#ifdef _WIN32
   if (!signature.empty() && *signature.rbegin() == '\r')
      signature.erase(signature.length() - 1, 1);
#endif

   // read the next line (that's the message)
   std::string message;
   std::getline(istr, message);
#ifdef _WIN32
   if (!message.empty() && *message.rbegin() == '\r')
      message.erase(message.length() - 1, 1);
#endif

   // verify the signature
   std::string computedSignature;
   Error error = sig(message, &computedSignature);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }
   if (signature != computedSignature)
   {
      LOG_ERROR_MESSAGE("Error parsing license status");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   // parse the json and verify it's an object
   return validateMessage(message, pJsonObject);
}

} // anonymous namespace

core::Error validateMessage(const std::string& message, json::Object* pJsonObject)
{
   // parse the json and verify it's an object
   json::Value statusJsonValue;
   if (!json::parse(message, &statusJsonValue) ||
       !json::isType<json::Object>(statusJsonValue))
   {
      LOG_ERROR_MESSAGE("Invalid json for license status: " + message);
      return systemError(boost::system::errc::wrong_protocol_type, ERROR_LOCATION);
   }

   // convert to object
   *pJsonObject = statusJsonValue.get_obj();
   return Success();
}

core::Error runLicenseManagerCommand(const LicenseManager& licenseManager,
                                     const std::string& command,
                                     const std::vector<std::string>& args,
                                     bool logStdErr,
                                     core::system::ProcessResult* pResult)
{
   std::vector<std::string> cmdWithArgs;
   cmdWithArgs.push_back(command);
   cmdWithArgs.insert(cmdWithArgs.end(), args.begin(), args.end());
   if (!licenseManager.proxy.empty())
   {
      std::string proxyOpt = "--proxy=";
      proxyOpt += licenseManager.proxy;
      cmdWithArgs.push_back(proxyOpt);
   }

   core::system::ProcessOptions options;

#ifdef _WIN32
   options.createNewConsole = true;
#endif

   core::Error error = core::system::runProgram(licenseManager.licenseManagerPath.absolutePath(),
                                                cmdWithArgs, "", options, pResult);
   if (error)
   {
      return error;
   }
   else if (pResult->exitStatus != EXIT_SUCCESS)
   {
      std::ostringstream errMsg;
      errMsg << "Error running license manager: ";
      errMsg << boost::algorithm::trim_copy(pResult->stdErr);
      errMsg << " (exitStatus=";
      errMsg << pResult->exitStatus;
      errMsg << ")";
      return core::systemError(boost::system::errc::invalid_argument, errMsg.str(), ERROR_LOCATION);
   }
   
   if (logStdErr)
   {
      std::string stdErr = boost::algorithm::trim_copy(pResult->stdErr);
      if (!stdErr.empty())
         LOG_WARNING_MESSAGE(stdErr);
   }
   return Success();
}

LicenseState parseLicenseState(const std::string& output)
{
   json::Object statusJson;
   Error error = validateSignedMessage(output, &statusJson);
   if (error)
      return LicenseState::expired();

   // read licensee if it exists; this doesn't exist for all license types so its omission is not an
   // error
   std::string licensee;
   json::readObject(statusJson, "licensee", &licensee);
      
   // read the timestamp
   double ts;
   error = json::readObject(statusJson, "ts", &ts);
   if (error)
   {
      LOG_ERROR(error);
      return LicenseState::expired(licensee);
   }

   // verify the proximity of the timestamp (must be within 120 seconds)
   using namespace date_time;
   double proximity = std::abs(millisecondsSinceEpoch() - ts);
   if (proximity > (120 * 1000))
   {
      LOG_ERROR_MESSAGE("Invalid timestamp for license verification");
      return LicenseState::expired(licensee);
   }

   // read the (optional) expiration field
   boost::posix_time::ptime expiration;
   double exp;
   error = json::readObject(statusJson, "expiration", &exp);
   if (!error)
      expiration = timeFromMillisecondsSinceEpoch(exp);

   // read the status
   std::string status;
   error = json::readObject(statusJson, "status", &status);
   if (error)
   {
      LOG_ERROR(error);
      return LicenseState::expired(licensee);
   }

   // sort out the rest based on the status
   if (status == "evaluation")
   {
      // read days left
      int daysLeft = 0;
      error = json::readObject(statusJson, "days-left", &daysLeft);
      if (error)
      {
         LOG_ERROR(error);
         return LicenseState::expired(licensee);
      }

      return LicenseState::evaluation(daysLeft, licensee);
   }
   else if (status == "activated")
   {
      // enforce expiration field
      if (expiration.is_not_a_date_time())
      {
         LOG_ERROR_MESSAGE("Activated status did not include expiration");
         return LicenseState::expired(licensee);
      }

      return LicenseState::activated(expiration, licensee);
   }
   else if (status == "expired")
   {
      return LicenseState::expired(expiration, licensee);
   }
   else
   {
      LOG_WARNING_MESSAGE("Unexpected status field: " + status);
      return LicenseState::expired(licensee);
   }
}

bool allowProductUsage(int gracePeriodDays)
{
   // get current license state
   LicenseState state = s_licenseState.get();

   // check for expired status
   if (state.status == LicenseExpired)
   {
      return isWithinGracePeriod(state.expiration, gracePeriodDays);
   }
   else
   {
      return true;
   }
}

std::string licensee()
{
   return s_licenseState.get().licensee;
}

std::string currentLicenseStateMessage(int gracePeriodDays, int warningWindowDays)
{
   std::string message;

   // get current license state
   LicenseState state = s_licenseState.get();

   // check for eval and inside warning window
   if (state.status == LicenseEvaluation)
   {
      if (state.daysLeft <= warningWindowDays)
      {
         message += "Evaluation period ends in ";
         message += formatDays(state.daysLeft);
         message += ". Please obtain a license to continue using the product.";
      }
   }

   // check for activated and near to expiration
   else if (state.status == LicenseActivated)
   {
      int daysLeft;
      if (isNearToExpiration(state.expiration, warningWindowDays, &daysLeft))
      {
         message += "Your license will expire in ";
         message += formatDays(daysLeft);
         message += ".";
      }
   }

   // check for expired but within grace period
   else if (state.status == LicenseExpired)
   {
      if (isWithinGracePeriod(state.expiration, gracePeriodDays))
      {
         message += "Your license has expired. Please obtain an ";
         message += "updated license to continue using the product.";
      }
   }

   return message;
}

bool updateLicenseState(const LicenseManager& licenseManager)
{
   return updateLicenseState(licenseManager, &s_licenseState);
}

void setLicenseExpired()
{
   s_licenseState.set(LicenseState::expired());
}

void acquireLicense(const LicenseManager& licenseManager,
                    const std::string& retrySeconds,
                    RunProgramFunction runProgram)
{
   acquireLicense(licenseManager.licenseManagerPath, retrySeconds, runProgram, &s_licenseState);
}

bool leaseResponse()
{
   LicenseState state = s_licenseState.get();
   return state.leaseResponse;
}

std::string licenseStatus(LicenseManager& licenseManager)
{
   std::vector<std::string> args;
   core::system::ProcessResult result;
   std::string command;
   switch (licenseManager.mode)
   {
   case core::activation::LICENSE_TRIAL:
   case core::activation::LICENSE_LOCAL:
   default:
      command = "status-offline";
      break;

   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_ENV:
   case core::activation::LICENSE_REMOTE_AUTO:
      command = "status-remote";
      break;
   }
   Error error = activation::runLicenseManagerCommand(licenseManager, command, args, true, &result);
   if (error)
   {
      LOG_ERROR(error);
      return "Unable to obtain license status.";
   }
   
   std::string output = boost::algorithm::trim_copy(result.stdOut);
   string_utils::convertLineEndings(&output, string_utils::LineEndingNative);
   
   json::Object statusJson;
   error = validateMessage(output, &statusJson);
   if (error)
   {
      return "Unable to obtain license status.";
   }
   
   std::stringstream message;
   if (command == "status-remote")
   {
      std::string licenseServer;
      error = json::readObject(statusJson, "license-server", &licenseServer);
      if (error)
      {
         LOG_ERROR(error);
         licenseServer = "unknown";
      }
      message << "Active lease from server: '" << licenseServer << "'";
   }
   else
   {
      std::string status;
      error = json::readObject(statusJson, "status", &status);
      if (error)
      {
         LOG_ERROR(error);
         return "Unable to determine license status.";
      }
      if (status == "evaluation")
      {
         std::string trialType;
         error = json::readObject(statusJson, "trial-type", &trialType);
         if (error)
         {
            LOG_ERROR(error);
            message << "Unknown ";
         }
         else if (trialType == "Verified")
         {
            message << "Verified ";
         }
         else if (trialType == "Unverified")
         {
            message << "Unverified ";
         }
         else
         {
            message << "Unknown ";
         }
         
         int daysLeft = 0;
         error = json::readObject(statusJson, "days-left", &daysLeft);
         if (error)
         {
            LOG_ERROR(error);
         }
         message << "trial (" << daysLeft << " days remaining)";
      }
      else if (status == "activated")
      {
         std::string key;
         error = json::readObject(statusJson, "product-key", &key);
         if (error)
         {
            LOG_ERROR(error);
            key = "unknown";
         }
         message << "Activated with key: " << key << "\n";
         
         boost::posix_time::ptime expiration;
         double exp;
         error = json::readObject(statusJson, "expiration", &exp);
         if (error)
         {
            LOG_ERROR(error);
         }
         else
         {
            expiration = date_time::timeFromMillisecondsSinceEpoch(exp);
         }
         
         if (expiration.is_not_a_date_time())
         {
            const char* pMsg = "Activated status did not include expiration";
            LOG_ERROR_MESSAGE(pMsg);
            message << pMsg;
         }
         else
         {
            message << "Your license will expire in ";
            
            // compute days left (provide a very long warning window so it 
            // always computes daysLeft
            int daysLeft = 0;
            if (isNearToExpiration(expiration, 32000, &daysLeft))
            {
               message << formatDays(daysLeft) << ".";
            }
            else
            {
               message << "[unable to determine] days.";
            }
         }
      }
      else if (status == "expired")
      {
         message << "Your license has expired. Please obtain an ";
         message << "updated license to continue using the product.";
      }
      else
      {
         message << "Unable to determine license status.";
      }

      bool connectionProblem = false;
      error = json::readObject(statusJson, "connection-problem", &connectionProblem);
      if (error)
      {
         LOG_ERROR(error);
      }
      else if (connectionProblem)
      {
         message << "\n\nThe license manager is currently unable to connect to the license server\n"
                 << "to verify the activation.\n\n";

         message << "Please ensure that you can make a connection to the activation server and\n"
                 << "then re-activate the product.\n\n";

         message << "If Internet connections are permanently unavailable on this system you\n"
                 << "should re-activate using an offline activation (click the Manage License\n"
                 << "button for details on offline activation).";
      }
   }
   return message.str();
}

} // namespace activation
} // namespace core
} // namespace rstudio
