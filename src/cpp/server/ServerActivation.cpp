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
#include <core/http/TcpIpBlockingClientSsl.hpp>
#include <core/http/URL.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/system/ShellUtils.hpp>
#include <core/system/System.hpp>
#include <core/system/Xdg.hpp>

#include "server-config.h"
#include <server/ServerScheduler.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessSupervisor.hpp>
#include <server/load_balancer/Config.hpp>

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

bool makeProductCheck()
{
   const std::string cdnHost = "cdn.posit.co";
   const std::string httpsPort = "443";

   std::string productKeyHash = core::activation::getProductKeyHash();
   if (productKeyHash.empty())
   {
      if (core::activation::isTrialLicense())
         productKeyHash = "trial";
      else
      {
         LOG_WARNING_MESSAGE("Skipping product check: no product key hash available.");
         return true; // No product key, but try again later in case a license gets added.
      }
   }
   
   LOG_INFO_MESSAGE("Performing product check.");
   const std::string productCheckUrl = "https://" + cdnHost + "/workbench/product-check";

   // Gather the needed information:
   // 1. id (SHA 256 has of the product key)
   // 2. product ("workbench")
   // 3. version (full calver)
   // 4. os (OS distribution as seen as ID in /etc/os-release)
   // 5. os_version (OS version as seen as VERSION_ID in /etc/os-release)
   // 6. arch (amd64, arm64, etc.)
   // 7. cluster_id (hostname - we have a cluster ID, but it's hard coded to 1 right now, so not useful)

   http::Fields queryParams;
   queryParams.push_back(std::make_pair("id", productKeyHash));
   queryParams.push_back(std::make_pair("product", "workbench"));
   queryParams.push_back(std::make_pair("version", RSTUDIO_VERSION));

   system::OSInfo osInfo;
   Error error = system::getOsInfo(&osInfo);
   if (error)
      LOG_ERROR_MESSAGE("Failed to get OS information for product check: " + error.asString());
   else
   {
      queryParams.push_back(std::make_pair("os", osInfo.osId));
      queryParams.push_back(std::make_pair("os_version", osInfo.osVersion));
   }

   std::string arch;
   if (boost::iequals(RSTUDIO_PACKAGE_ARCH, "aarch64") || boost::iequals(RSTUDIO_PACKAGE_ARCH, "arm64"))
      arch = "arm64";
   else if (boost::iequals(RSTUDIO_PACKAGE_ARCH, "x86_64") || boost::iequals(RSTUDIO_PACKAGE_ARCH, "amd64"))
      arch = "amd64";
   else
      arch = "unknown";

   queryParams.push_back(std::make_pair("arch", arch));

   const auto& lbConfig = load_balancer::config();
   if (lbConfig.isActive())
      queryParams.push_back(std::make_pair("cluster_id", lbConfig.localNode().host));
   else
   {
      queryParams.push_back(std::make_pair("cluster_id", system::getHostname()));
   }

   std::string queryString;
   http::util::buildQueryString(queryParams, &queryString);

   std::string fullUri = productCheckUrl + "?" + queryString;
   std::string userAgent = boost::str(boost::format("Posit Workbench/%1% (%2%; %3%; %4%)") % RSTUDIO_VERSION
                     % osInfo.osId % osInfo.osVersion % arch);

   // Create request
   http::Request request;
   request.setMethod("GET");
   request.setUri(fullUri);
   request.setHost(cdnHost);
   request.addHeader("User-Agent", userAgent);

   http::Response response;
   LOG_DEBUG_MESSAGE("Sending product check request to " + request.uri());
   error = http::sendSslRequest(
      request.host(),
      httpsPort,
      true,
      boost::posix_time::seconds(30),
      request,
      &response);
   
   const std::string instructions = ". This may indicate that this Workbench installation is unable to "
      "reach cdn.posit.co. To remove this message, either modify your network settings to allow the "
      "Workbench installation to reach cdn.posit.co, or disable the product check. To disable the "
      "product check, set " kServerProductCheck " to 0 in the '" +
      FilePath(system::xdg::systemConfigDir()).completePath("rserver.conf").getAbsolutePath() +
      "' configuration file and restart Workbench.";
   if (error)
      LOG_ERROR_MESSAGE("Product check failed:" + error.asString() + instructions);
   else if (response.statusCode() == 200)
      LOG_INFO_MESSAGE("Product check successful.");
   else
      LOG_WARNING_MESSAGE("Product check returned status: " + 
                         safe_convert::numberToString(response.statusCode()) +
                         instructions);

   // Keep this command running periodically
   return true;
}

bool shouldProductCheck()
{
   bool enabled = getServerBoolOption(kServerProductCheck);
   if (!enabled)
      LOG_INFO_MESSAGE("Product check is disabled by the configuration.");

   FilePath forceDisabledFile = FilePath(system::xdg::systemConfigDir()).completePath("product-check-disabled");
   bool forceDisabled = forceDisabledFile.exists();

   if (forceDisabled)
      LOG_INFO_MESSAGE("Product check is disabled by the existence of " + forceDisabledFile.getAbsolutePath());

   return enabled && !forceDisabled;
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
            "product license cannot be loaded.");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   // Start the product check, if enabled
   // This needs to happen after the license state is initialized, since the product check
   // requires the product key to be set.
   if (shouldProductCheck())
   {
      LOG_INFO_MESSAGE("Starting product check...");
      makeProductCheck();
      // Schedule the product check to run once a day, starting now
      scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
         new PeriodicCommand(boost::posix_time::hours(24),
                             boost::bind(makeProductCheck),
                             false)));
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
