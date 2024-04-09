/*
 * ServerActivation.cpp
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

#include <core/activation/Activation.hpp>

#include <boost/format.hpp>
#include <boost/bind/bind.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/DateTime.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/system/ShellUtils.hpp>

#include <server/ServerScheduler.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessSupervisor.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace activation {

namespace {

const int kGracePeriodDays = 30;

// Mechanism for tracking the state of the floating license manager
enum FloatingState
{
   // The floating license manager either has not started or is not currently running.
   NotStarted,

   // The floating license manager is in the process of starting.
   Starting,

   // The floating license manager is running. It either currently holds a lease or is attempting to
   // acquire one.
   Running,

   // The floating license manager is running, but has pending license changes that require it to
   // restart.
   ReloadNeeded,

   // The floating license manager is in the process of quitting and restarting.
   ReloadPending
};
std::atomic<FloatingState> s_floating(NotStarted);

void acquireLicense();

void ensureLauncherPermitted()
{
   // check to ensure that launcher sessions are not enabled if this license
   // does not allow usage of the launcher - if they are, spit out a warning
   if (!core::activation::launcherEnabled(kGracePeriodDays) && getServerBoolOption(kLauncherSessionsEnabled))
   {
      LOG_WARNING_MESSAGE("Configuration " kLauncherSessionsEnabled " set but license "
                          "does not permit usage of the Job Launcher. "
                          "Sessions will be launched locally.");
   }
}

bool updateLicenseState()
{
   core::activation::LicenseManager lmInfo;
   lmInfo.licenseManagerPath = getServerPathOption(kServerLicenseManagerPath);
   core::activation::updateLicenseState(lmInfo);

   // if the license manager doesn't exist then we are unlicensed
   if (!lmInfo.licenseManagerPath.exists())
   {
      core::activation::setLicenseExpired();
   }

   return true; // keep running this command periodically
}

void onLicenseAcquired()
{
   LOG_INFO_MESSAGE("License acquired successfully");
   ensureLauncherPermitted();
}

void onLicenseFailure(const Error& error)
{
   LOG_ERROR_MESSAGE("Error acquiring server license: " + error.asString());
}

core::Error launchLicenseManager(
   const std::string& exe,
   const std::vector<std::string>& args,
   const system::ProcessOptions& options,
   const system::ProcessCallbacks& callbacks)
{
   LOG_INFO_MESSAGE("Starting floating license manager " + exe);

   system::ProcessCallbacks cb(callbacks);

   // Shadow the start callback
   cb.onStarted = [callbacks](system::ProcessOperations& ops)
   {
      s_floating = Running;
      if (callbacks.onStarted)
      {
         callbacks.onStarted(ops);
      }
   };

   // Shadow the continue callback with one that can end the process if a reload is needed
   cb.onContinue = [callbacks](system::ProcessOperations& ops)
   {
      // Check to see if we need to end the process
      if (s_floating == ReloadNeeded)
      {
         LOG_INFO_MESSAGE("Reloading floating license information...");

         // Indicate that a reload is pending to trigger a relaunch when the process exits. We need
         // to wait for the process to fully exit before attempting to reload the license state,
         // since the license manager releases the lease during shutdown.
         s_floating = ReloadPending;

         // Returning false from a continue callback causes the process to end.
         return false;
      }
      if (callbacks.onContinue)
      {
         return callbacks.onContinue(ops);
      }
      return true;
   };

   // Shadow the exit callback with one that will restart the license manager when needed for a
   // reload.
   cb.onExit = [callbacks](int status)
   {
      if (s_floating == ReloadPending)
      {
         // It's generally an error if the license manager exits, but if we were expecting it due to
         // an in-progress reload, then attempt to re-acquire the license instead.
         acquireLicense();
         return; 
      }

      // Ordinary exit; usually indicates we were not able to acquire a license. 
      s_floating = NotStarted;

      if (callbacks.onExit)
      {
         return callbacks.onExit(status);
      }
   };


   return process_supervisor::runProgram(exe, args, options, cb);
}

void acquireLicense()
{
   // acquire path to license manager binary
   core::activation::LicenseManager lmInfo;
   lmInfo.licenseManagerPath = getServerPathOption(kServerLicenseManagerPath);
   if (!lmInfo.licenseManagerPath.exists())
   {
      LOG_ERROR_MESSAGE("Unable to acquire license: license manager not found: " + lmInfo.licenseManagerPath.getAbsolutePath());
      core::activation::setLicenseExpired();
   }

   s_floating = Starting;

   core::activation::acquireLicense(
      lmInfo,
      options().getOverlayOption(kServerLicenseRetrySeconds),
      launchLicenseManager,
      boost::bind(onLicenseAcquired),
      onLicenseFailure);
}

} // anonymous namespace

bool allowProductUsage()
{
   return core::activation::allowProductUsage(kGracePeriodDays);
}

bool launcherEnabled()
{
   return core::activation::launcherEnabled(kGracePeriodDays);
}

bool expirationFilter(const core::http::Request& request,
                      core::http::Response* pResponse)
{
   if (!allowProductUsage())
   {
      LOG_ERROR_MESSAGE("Invalid Posit Workbench license - redirecting http request to license expired page");

      pResponse->setStatusCode(http::status::Ok);
      pResponse->setNoCacheHeaders();
      FilePath wwwPath(server::options().wwwLocalPath());
      pResponse->setFile(wwwPath.completePath("expired.htm"), request);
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
   int warningWindowDays = safe_convert::stringTo<int>(
         options().getOverlayOption(kServerLicenseWarningDays), 15);
   std::string message = core::activation::currentLicenseStateMessage(
                                                       kGracePeriodDays, warningWindowDays);
   if (!message.empty())
      pResponse->setResult(message);
}

Error initialize()
{
   std::string licenseType(options().getOverlayOption(kServerLicenseType));
   if (licenseType.empty() || licenseType == kLicenseTypeLocal)
   {
      // update license state
      updateLicenseState();
      ensureLauncherPermitted();

      // schedule periodic additional updates
      scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
         new PeriodicCommand(boost::posix_time::hours(12),
                             boost::bind(updateLicenseState),
                             false)));
   }
   else if (licenseType == kLicenseTypeRemote)
   {
      // acquire our initial lease on the floating license
      acquireLicense();
   }
   else
   {
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE("Unrecognized license type '" + licenseType + "'; "
            "product license cannot not be loaded.");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   return Success();
}

// Refreshes the licensing state by invoking the license manager. 
bool reloadConfiguration()
{
   std::string licenseType(options().getOverlayOption(kServerLicenseType));
   if (licenseType.empty() || licenseType == kLicenseTypeLocal)
   {
      // Reload license right away (invokes license-manager binary)
      LOG_INFO_MESSAGE("Reloading license information...");
      updateLicenseState();
      LOG_INFO_MESSAGE("License information reloaded");
   }
   else
   {
      if (s_floating == NotStarted)
      {
         LOG_INFO_MESSAGE("Reloading floating license...");
         // The floating license manager is not running; start it to pick up the new license.
         acquireLicense();
      }
      else if (s_floating == Running)
      {
         LOG_INFO_MESSAGE("Scheduling a reloading of floating license...");
         // The floating license manager is already running, so schedule reload of licensing state
         // for later; floating license retry is asynchronous since we need to release the old
         // license first.
         s_floating = ReloadNeeded;
      }
   }

   // Consider this to always be successful
   return true;
}

} // namespace activation
} // namespace server
} // namespace rstudio
