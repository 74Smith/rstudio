/*
 * ServerActivation.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ServerActivation.hpp"

#include <boost/format.hpp>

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
#include <server/ServerUriHandlers.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>

#include "activation/ActivationMessage.hpp"

using namespace core;

namespace server {
namespace activation {
  
namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

enum LicenseStatus
{
   LicenseActivated,
   LicenseEvaluation,
   LicenseExpired
};

struct LicenseState
{
   // default state is unactivated
   LicenseState()
      : status(LicenseExpired), daysLeft(0)
   {
   }

   // some creation helpers

   static LicenseState evaluation(int daysLeft)
   {
      LicenseState state;
      state.status = LicenseEvaluation;
      state.daysLeft = daysLeft;
      return state;
   }

   static LicenseState activated(boost::posix_time::ptime expiration)
   {
      LicenseState state;
      state.status = LicenseActivated;
      state.expiration = expiration;
      return state;
   }

   static LicenseState expired(boost::posix_time::ptime expiration =
                                                boost::posix_time::ptime())
   {
      LicenseState state;
      state.status = LicenseExpired;
      state.expiration = expiration;
      return state;
   }


   // activated, evaluation, or expired
   LicenseStatus status;

   // for LicenseEvaluation there will also be daysLeft
   int daysLeft;

   // for LicenseActivated there is always an expiration time
   // for LicenseExpired there might be an expiration time (which we can
   // use to provide a grace period)
   boost::posix_time::ptime expiration;
};

// current license state
thread::ThreadsafeValue<LicenseState> s_licenseState;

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
   Error error = ::activation::sig(message, &computedSignature);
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

   // verify the proximity of the timestamp
   using namespace date_time;
   double proximity = std::abs(millisecondsSinceEpoch() - ts);
   if (proximity > 100)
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
         LOG_ERROR_MESSAGE("Activated status did not inlcude expiration");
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


// update the license state
bool updateLicenseState()
{
   // build command
   FilePath licenseManagerPath = getServerPathOption(kServerLicenseManagerPath);

   // if the license manager doesn't exist then we are unlicensed
   if (!licenseManagerPath.exists())
   {
      s_licenseState.set(LicenseState::expired());
      return true; // keep running this command periodically
   }

   // add args
   std::vector<std::string> args;
   args.push_back("verify");

   // execute command
   core::system::ProcessResult result;
   Error error = core::system::runProgram(licenseManagerPath.absolutePath(),
                                          args,
                                          "",
                                          core::system::ProcessOptions(),
                                          &result);
   if (error)
   {
      LOG_ERROR(error);
      s_licenseState.set(LicenseState::expired());
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Error running license manager: " + result.stdErr);
      s_licenseState.set(LicenseState::expired());
   }
   else
   {
      s_licenseState.set(parseLicenseState(result.stdOut));
   }

   // for scheduler to indicate that we want to get called again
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

void handleUpdateLicenseState(const std::string&,
                              const http::Request&,
                              core::http::Response* pResponse)
{
   updateLicenseState();
   pResponse->setStatusCode(http::status::Ok);
}


} // anonymous namespace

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
      pResponse->setStatusCode(http::status::ServiceUnavailable);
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
   // update license state
   updateLicenseState();

   // schedule periodic additional updates (disabled while we debug
   // why librserver.so can't be found on periodic updates on our
   // test/beta/topaz servers)
   /*
   scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
      new PeriodicCommand(boost::posix_time::hours(12),
                          updateLicenseState,
                          false)));
   */

   // allow manual update of license state via url
   server::uri_handlers::addBlocking(
            "/update-license-state",
            auth::secureHttpHandler(handleUpdateLicenseState, true));

   return Success();
}

} // namespace activation
} // namespace server

