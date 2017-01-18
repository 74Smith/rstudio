/*
 * ServerActivation.cpp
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


#include "ServerActivation.hpp"
#include "ServerActivationRemote.hpp"
#include "ServerActivationLocal.hpp"

#include <boost/format.hpp>
#include <boost/bind.hpp>

#include <core/Error.hpp>
#include <core/Thread.hpp>
#include <core/DateTime.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/system/ShellUtils.hpp>

#include <server/ServerScheduler.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>

#include "activation/ActivationMessage.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace activation {
  
namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

// license manager process supervisor (only used for floating licensing)
core::system::ProcessSupervisor s_processSupervisor;

// current license state
thread::ThreadsafeValue<LicenseState> s_licenseState;

bool pollProcessSupervisor() 
{
   s_processSupervisor.poll();
   return true;
}

bool isWithinGracePeriod(boost::posix_time::ptime expiration)
{
   using namespace boost::posix_time;
   ptime now = microsec_clock::universal_time();
   if ((now - expiration) < hours(kGracePeriodDays * 24))
      return true;
   else
      return false;
}

bool isNearToExpiration(boost::posix_time::ptime expiration, int* pDaysLeft)
{
   using namespace boost::posix_time;
   ptime now = microsec_clock::universal_time();
   boost::posix_time::time_duration timeUntilExpires = expiration - now;
   if (timeUntilExpires < hours(kWarningWindowDays * 24))
   {
      // ensure fractional days below 1 are reported as 1
      *pDaysLeft = std::max(timeUntilExpires.hours() / 24, 1);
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

} // anonymous namespace

LicenseState parseLicenseState(const std::string& output)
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
   Error error = rstudio::activation::sig(message, &computedSignature);
   if (error)
   {
      LOG_ERROR(error);
      return LicenseState::expired();
   }
   if (signature != computedSignature)
   {
      LOG_ERROR_MESSAGE("Error parsing license status");
      return LicenseState::expired();
   }

   // parse the json and verify it's an object
   json::Value statusJsonValue;
   if (!json::parse(message, &statusJsonValue) ||
       !json::isType<json::Object>(statusJsonValue))
   {
      LOG_ERROR_MESSAGE("Invalid json for license status: " + message);
      return LicenseState::expired();
   }

   // convert to object
   json::Object statusJson = statusJsonValue.get_obj();

   // read the timestamp
   double ts;
   error = json::readObject(statusJson, "ts", &ts);
   if (error)
   {
      LOG_ERROR(error);
      return LicenseState::expired();
   }

   // verify the proximity of the timestamp (must be within 120 seconds)
   using namespace date_time;
   double proximity = std::abs(millisecondsSinceEpoch() - ts);
   if (proximity > (120 * 1000))
   {
      LOG_ERROR_MESSAGE("Invalid timestamp for license verification");
      return LicenseState::expired();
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
      return LicenseState::expired();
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
         return LicenseState::expired();
      }

      return LicenseState::evaluation(daysLeft);
   }
   else if (status == "activated")
   {
      // enforce expiration field
      if (expiration.is_not_a_date_time())
      {
         LOG_ERROR_MESSAGE("Activated status did not include expiration");
         return LicenseState::expired();
      }

      return LicenseState::activated(expiration);
   }
   else if (status == "expired")
   {
      return LicenseState::expired(expiration);
   }
   else
   {
      LOG_WARNING_MESSAGE("Unexpected status field: " + status);
      return LicenseState::expired();
   }
}

bool allowProductUsage()
{
   // get current license state
   LicenseState state = s_licenseState.get();

   // check for expired status
   if (state.status == LicenseExpired)
   {
      return isWithinGracePeriod(state.expiration);
   }
   else
   {
      return true;
   }
}

bool expirationFilter(const core::http::Request& request,
                      core::http::Response* pResponse)
{
   if (!allowProductUsage())
   {
      pResponse->setStatusCode(http::status::Ok);
      pResponse->setNoCacheHeaders();
      FilePath wwwPath(server::options().wwwLocalPath());
      pResponse->setFile(wwwPath.complete("expired.htm"), request);
      return false;
   }
   else
   {
      return true;
   }
}

void handleInitMessagesRequest(const json::JsonRpcRequest& request,
                               json::JsonRpcResponse* pResponse)
{
   // get current license state
   LicenseState state = s_licenseState.get();

   // check for eval and inside warning window
   if (state.status == LicenseEvaluation)
   {
      if (state.daysLeft <= kWarningWindowDays)
      {
         pResponse->setResult(
            "RStudio Server evaluation period ends in " +
            formatDays(state.daysLeft) + ". "
            "Please obtain a license to continue using the product.");
      }
   }

   // check for activated and near to expiration
   else if (state.status == LicenseActivated)
   {
      int daysLeft;
      if (isNearToExpiration(state.expiration, &daysLeft))
      {
         pResponse->setResult(
            "Your license to RStudio Server will expire in " +
            formatDays(daysLeft) + ".");
      }
   }

   // check for expired but within grace period
   else if (state.status == LicenseExpired)
   {
      if (isWithinGracePeriod(state.expiration))
      {
         pResponse->setResult(
            "Your license to RStudio Server has expired. Please obtain an "
            "updated license to continue using the product.");

      }
   }
}

Error initialize()
{
   std::string licenseType(options().getOverlayOption(kServerLicenseType));
   if (licenseType.empty() || licenseType == kLicenseTypeLocal)
   {
      // update license state
      updateLicenseState(&s_licenseState);

      // schedule periodic additional updates
      scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
         new PeriodicCommand(boost::posix_time::hours(12),
                             boost::bind(updateLicenseState, &s_licenseState),
                             false)));
   }
   else if (licenseType == kLicenseTypeRemote)
   {
      // acquire our initial lease on the floating license
      acquireLicense(s_processSupervisor, &s_licenseState);

      // poll the license manager every second for status changes
      scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
         new PeriodicCommand(boost::posix_time::seconds(1),
                    boost::bind(pollProcessSupervisor),
                    false // don't poll immediately
                    )));
   }
   else 
   {
      s_licenseState.set(LicenseState::expired());
      LOG_ERROR_MESSAGE("Unrecognized license type '" + licenseType + "'; "
            "product license cannot not be loaded.");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }
   return Success();
}

} // namespace activation
} // namespace server
} // namespace rstudio

