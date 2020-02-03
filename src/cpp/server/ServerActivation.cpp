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

#include <core/activation/Activation.hpp>

#include <boost/format.hpp>
#include <boost/bind.hpp>

#include <shared_core/Error.hpp>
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
#include <server/ServerProcessSupervisor.hpp>

#include "monitor/audit/AuditConstants.hpp"
#include "ServerMonitor.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace activation {

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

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

void warnSessionAuditingEnabled()
{
   // only spit out a warning if R Session Auditing has not been explicitly disabled
   // (we assume the user knows what they are doing if this is explicitly disabled)
   if (core::activation::users() > 0 &&
       !getServerBoolOption(kAuditRSessions) &&
       isOptionDefault(kAuditRSessions))
   {
      LOG_WARNING_MESSAGE("Your license is configured for named user licensing, but"
                          " session auditing is not enabled via the " kAuditRSessions
                          " setting in rserver.conf. You should enable it to continue"
                          " using the product.");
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
      return true; // keep running this command periodically
   }

   return core::activation::updateLicenseState(lmInfo);
}

void onLicenseAcquired()
{
   ensureLauncherPermitted();
   warnSessionAuditingEnabled();
}

void acquireLicense()
{
   // acquire path to license manager binary
   core::activation::LicenseManager lmInfo;
   lmInfo.licenseManagerPath = getServerPathOption(kServerLicenseManagerPath);
   if (!lmInfo.licenseManagerPath.exists())
      core::activation::setLicenseExpired();

   core::activation::acquireLicense(
      lmInfo,
      options().getOverlayOption(kServerLicenseRetrySeconds),
      boost::bind(process_supervisor::runProgram, _1, _2, _3, _4),
      boost::bind(onLicenseAcquired));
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
   std::string message = core::activation::currentLicenseStateMessage(
                                                       kGracePeriodDays, kWarningWindowDays);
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

} // namespace activation
} // namespace server
} // namespace rstudio
