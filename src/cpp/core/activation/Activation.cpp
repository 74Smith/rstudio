/*
 * Activation.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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
#include <shared_core/SafeConvert.hpp>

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
   bool nearToExpiration = (timeUntilExpires < hours(warningWindowDays * 24));

   // ensure fractional days below 1 are reported as 1
   int daysLeft = gsl::narrow_cast<int>(timeUntilExpires.hours() / 24);
   *pDaysLeft = std::max(daysLeft, 1);

   return nearToExpiration;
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
   if (statusJsonValue.parse(message) ||
       !json::isType<json::Object>(statusJsonValue))
   {
      LOG_ERROR_MESSAGE("Invalid json for license status: " + message);
      return systemError(boost::system::errc::wrong_protocol_type, ERROR_LOCATION);
   }

   // convert to object
   *pJsonObject = statusJsonValue.getValue<json::Object>();
   return Success();
}

std::string getLicenseEditionString(LicenseEdition edition)
{
   switch(edition)
   {
      case RSPLegacy:
         return "RSP Legacy";
      case Basic:
         return "Basic";
      case Standard:
         return "Standard";

      default:
         return "Advanced";
   }
}

std::string getLicenseEditionFeatureString(EditionFeature feature)
{
   switch(feature)
   {
      case LoadBalancing:
         return "load-balancing";

      default:
         return "Unknown";
   }
}

LicenseEdition readLicenseEdition(const std::string& editionStr)
{
   if (editionStr == "0")
      return RSPLegacy;
   else if (editionStr == "1")
      return Basic;
   else if (editionStr == "2")
      return Standard;
   else
      return Advanced;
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

   core::system::ProcessOptions options;

#ifdef _WIN32
   options.createNewConsole = true;
#endif

   core::Error error = core::system::runProgram(licenseManager.licenseManagerPath.getAbsolutePath(),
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
   json::readObject(statusJson, "licensee", licensee);

   // read result code if it exists
   LicError code = LicError::OK;
   int licResult = 0;
   error = json::readObject(statusJson, "result", licResult);
   if (!error)
      code = static_cast<activation::LicError>(licResult);

   // read the timestamp
   double ts = 0.0;
   error = json::readObject(statusJson, "ts", ts);
   if (error)
   {
      LOG_ERROR(error);
      return LicenseState::expired(licensee, code);
   }

   // verify the proximity of the timestamp (must be within 120 seconds)
   using namespace date_time;
   double proximity = std::abs(millisecondsSinceEpoch() - ts);
   if (proximity > (120 * 1000))
   {
      LOG_ERROR_MESSAGE("Invalid timestamp for license verification");
      return LicenseState::expired(licensee, code);
   }

   // read the (optional) expiration field
   boost::posix_time::ptime expiration;
   double exp;
   error = json::readObject(statusJson, "expiration", exp);
   if (!error)
      expiration = timeFromMillisecondsSinceEpoch(gsl::narrow_cast<int64_t>(exp));

   // read the status
   std::string status;
   error = json::readObject(statusJson, "status", status);
   if (error)
   {
      LOG_ERROR(error);
      return LicenseState::expired(licensee, code);
   }
   // sort out the rest based on the status
   if (status == "evaluation")
   {
      // read days left
      int daysLeft = 0;
      error = json::readObject(statusJson, "days-left", daysLeft);
      if (error)
      {
         LOG_ERROR(error);
         return LicenseState::expired(licensee, code);
      }

      return LicenseState::evaluation(daysLeft, licensee, 
            0, // unlimited users 
            0, // unlimited sessions,
            true, // enable launcher
            code);

   }
   else if (status == "activated")
   {
      // read optional max concurrent users
      // we read this as a signed int because the JSON library we use cannot properly decipher 0 as
      // a uint
      // the field is exposed as an unsigned int
      std::string concurrentUsers;
      error = json::getOptionalParam(statusJson, "users", std::string(), &concurrentUsers);
      if (error)
      {
         LOG_ERROR(error);
      }
      uint32_t users = safe_convert::stringTo(concurrentUsers, 0);

      // read optional max concurrent sessions
      // we read this as a signed int because the JSON library we use cannot properly decipher 0 as
      // a uint
      // the field is exposed as an unsigned int
      std::string concurrentSessions;
      error = json::getOptionalParam(statusJson, "sessions", std::string(), &concurrentSessions);
      if (error)
      {
         LOG_ERROR(error);
      }
      uint32_t sessions = safe_convert::stringTo(concurrentSessions, 0);

      std::string launcherEnabledStr;
      error = json::getOptionalParam(statusJson, "enable-launcher", std::string(), &launcherEnabledStr);
      if (error)
      {
         LOG_ERROR(error);
      }
      bool launcherEnabled = launcherEnabledStr == "1";

      // When launcher is disabled, we know the license is a legacy license.
      // Otherwise, we read the edition from the license. When no edition is specified, we assume
      // the license is Advanced.
      LicenseEdition edition;
      if (!launcherEnabled)
      {
         edition = LicenseEdition::RSPLegacy;
      }
      else
      {
         // read optional license edition
         std::string editionStr;
         error = json::getOptionalParam(statusJson, "edition", std::string(), &editionStr);
         if (error)
         {
            LOG_ERROR(error);
         }

         edition = editionStr.empty() ? LicenseEdition::Advanced : readLicenseEdition(editionStr);
      }
      LOG_INFO_MESSAGE("Using license edition " + getLicenseEditionString(edition));

      // enforce expiration field
      if (expiration.is_not_a_date_time())
      {
         LOG_ERROR_MESSAGE("Activated status did not include expiration");
         return LicenseState::expired(licensee, code);
      }

      return LicenseState::activated(expiration, licensee, users, sessions, launcherEnabled, code, edition);
   }
   else if (status == "expired")
   {
      return LicenseState::expired(expiration, licensee, code);
   }
   else
   {
      LOG_WARNING_MESSAGE("Unexpected status field: " + status);
      return LicenseState::expired(licensee, code);
   }
}

bool allowProductUsage(int gracePeriodDays, LicError* pLicError)
{
   // get current license state
   LicenseState state = s_licenseState.get();

   if (pLicError)
      *pLicError = state.lastResponseCode;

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

std::string currentLicenseStateMessage(int gracePeriodDays, int warningWindowDays, bool includeNonAlert)
{
   std::string message;

   // get current license state
   LicenseState state = s_licenseState.get();

   // check for eval and inside warning window
   if (state.status == LicenseEvaluation)
   {
      if (state.daysLeft <= warningWindowDays || includeNonAlert)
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
      if (isNearToExpiration(state.expiration, warningWindowDays, &daysLeft) || includeNonAlert)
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
      else
      {
         message += "Your license has expired. Please obtain an updated ";
         message += "license to resume using the product.";
      }
   }

   return message;
}

std::string state()
{
   LicenseState state = s_licenseState.get();
   switch (state.status)
   {
      case LicenseEvaluation:
         return "Trial";
      case LicenseActivated:
         return "Activated";
      case LicenseExpired:
         return "Expired";
   }

   return "Unknown";
}

int daysLeft()
{
   LicenseState state = s_licenseState.get();
   if (state.status == LicenseEvaluation)
   {
      return state.daysLeft;
   }
   else
   {
      int daysLeft;
      isNearToExpiration(state.expiration, 0, &daysLeft);
      return daysLeft;
   }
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
                    RunProgramFunction runProgram,
                    LicenseAcquiredFunction onLicenseAcquired,
                    LicenseFailureFunction onLicenseFailure)
{
   acquireLicense(licenseManager.licenseManagerPath,
                  retrySeconds,
                  runProgram,
                  onLicenseAcquired,
                  onLicenseFailure,
                  &s_licenseState);
}

bool leaseResponse()
{
   LicenseState state = s_licenseState.get();
   return state.leaseResponse;
}

uint32_t users()
{
   LicenseState state = s_licenseState.get();
   return state.users;
}

uint32_t sessions()
{
   LicenseState state = s_licenseState.get();
   return state.sessions;
}

bool launcherEnabled(int gracePeriodDays)
{
   LicenseState state = s_licenseState.get();

   // allow launcher if license is expired but within grace period
   // we are unable to actually check if the launcher SHOULD be enabled
   // (since the regular license is expired), but we want to make sure
   // that users that could previously use the launcher can still use it
   // if their license is expired within the grace period
   if (state.status == LicenseExpired)
   {
      return isWithinGracePeriod(state.expiration, gracePeriodDays);
   }
   else
   {
      return state.launcherEnabled;
   }
}

std::string getLicenseEditionString()
{
   LicenseState state = s_licenseState.get();
   return getLicenseEditionString(state.edition);
}

// WARNING!!! This is a temporary function that must be removed before release
void setLicenseEdition(const std::string& licenseEdition)
{
   LicenseState state = s_licenseState.get();
   state.edition = readLicenseEdition(licenseEdition);
   s_licenseState.set(state);
   LOG_INFO_MESSAGE("Using license edition: " + getLicenseEditionString(state.edition));
}

void getLicenseEdition(LicenseEdition* pLicenseEdition)
{
   LicenseState state = s_licenseState.get();
   *pLicenseEdition = state.edition;
}

std::string getLicenseEditionWarning(
   EditionFeature feature, LicenseEdition minimumRequiredEdition)
{
   return "The " + getLicenseEditionFeatureString(feature) + " feature requires a " +
          getLicenseEditionString(minimumRequiredEdition) + " license," + " and you are currently" +
          " using a " + getLicenseEditionString() + " license. This feature has been disabled. " +
          "Please contact Posit Support to upgrade your license.";
}

bool isFeatureAllowed(EditionFeature feature)
{
   LicenseEdition edition;
   getLicenseEdition(&edition);

   bool allowed = true;
   LicenseEdition minimumRequiredEdition;
   switch (feature)
   {
      case LoadBalancing:
         if (edition == LicenseEdition::Basic)
         {
            minimumRequiredEdition = LicenseEdition::Standard;
            allowed = false;
         }
         break;
      default:
         return true;
   }
   if (!allowed)
      LOG_WARNING_MESSAGE(getLicenseEditionWarning(feature, minimumRequiredEdition));
   return allowed;
}

boost::posix_time::ptime expiration()
{
   LicenseState state = s_licenseState.get();
   return state.expiration;
}

} // namespace activation
} // namespace core
} // namespace rstudio
