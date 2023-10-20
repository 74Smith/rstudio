/*
 * ServerMonitor.cpp
 * 
 * Copyright (C) 2009-20 RStudio, PBC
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

#include "ServerMonitor.hpp"

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>

#include <core/LogOptions.hpp>
#include <core/activation/Activation.hpp>
#include <core/gatekeeper/FeatureGating.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/Environment.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerProcessMonitor.hpp>

#include <monitor/MonitorConstants.hpp>
#include <monitor/audit/AuditConstants.hpp>

#include "monitor/MonitorConstants.hpp"

#include <unistd.h>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace monitor {

namespace {

void changeOwnerToServerUser(const FilePath& filePath,
                             core::FileMode mode)
{
   system::User serverUser;
   Error error = system::User::getUserFromIdentifier(server::options().serverUser(), serverUser);
   if (error)
      LOG_ERROR(error);
   else
   {
      // change owner
      error = filePath.changeOwnership(serverUser, true);
      if (error)
         LOG_ERROR(error);
   }

   // change permissions
   error = filePath.changeFileMode(mode);
   if (error)
      LOG_ERROR(error);
}

void ensureMonitorDataDirectory(const FilePath& dataPath)
{
   // ensure path is created and change it's owner if necessary
   Error error = dataPath.ensureDirectory();
   if (error)
      LOG_ERROR(error);

   if (core::system::effectiveUserIsRoot())
   {
      changeOwnerToServerUser(dataPath, core::FileMode::USER_READ_WRITE_EXECUTE);
   }
}

void ensureMonitorDataDirectories()
{
   FilePath dataPath = getServerPathOption(kMonitorDataPath);
   ensureMonitorDataDirectory(dataPath);
   ensureMonitorDataDirectory(dataPath.completeChildPath(kMonitorRrdDir));
   ensureMonitorDataDirectory(dataPath.completeChildPath(kMonitorLogDir));
   ensureMonitorDataDirectory(dataPath.completeChildPath(kMonitorEventsDir));
   ensureMonitorDataDirectory(dataPath.completeChildPath(kMonitorCommandsDir));
   ensureMonitorDataDirectory(dataPath.completeChildPath(kMonitorEggCache));

   FilePath auditDataPath = getServerPathOption(kAuditDataPath);
   ensureMonitorDataDirectory(auditDataPath);
   ensureMonitorDataDirectory(auditDataPath.completeChildPath(kAuditRConsoleDir));
   ensureMonitorDataDirectory(auditDataPath.completeChildPath(kAuditRSessionsDir));

   // convert ownership of rdd files
   FilePath rrdPath = dataPath.completeChildPath(kMonitorRrdDir);
   if (core::system::effectiveUserIsRoot())
   {
      std::vector<FilePath> rrdFiles;
      Error error = rrdPath.getChildren(rrdFiles);
      if (!error)
      {
         std::for_each(rrdFiles.begin(),
                       rrdFiles.end(),
                       boost::bind(changeOwnerToServerUser,
                          _1, core::FileMode::USER_READ_WRITE));
      }
      else
      {
         LOG_ERROR(error);
      }
   }
}

void forwardOption(const std::string& option, std::vector<std::string>* pArgs)
{
   pArgs->push_back("--" + option);
   pArgs->push_back(server::options().getOverlayOption(option));
}

void forwardOption(const std::string& option, std::vector<std::string>* pArgs, const std::string& optionValue)
{
   pArgs->push_back("--" + option);
   pArgs->push_back(optionValue);
}

std::string monitorInterval()
{
   return safe_convert::numberToString(
               server::options().monitorIntervalSeconds());
}

void setSharedSecret(core::system::Options* pEnvironment)
{
   pEnvironment->push_back(std::make_pair(
                              kMonitorSharedSecretEnvVar,
                              server::options().monitorSharedSecret()));
}

void registerMonitorProcess()
{
   // pass monitor args
   std::vector<std::string> args;

   forwardOption(kMonitorDomainSocket, &args, monitorSocketPath().getAbsolutePath());
   forwardOption(kMonitorDataPath, &args);
   forwardOption(kMonitorRStudioSessionMetrics, &args);
   forwardOption(kMonitorStderrEnabled, &args);
   forwardOption(kMonitorIntervalSeconds, &args, monitorInterval());

   // Auditing R Console and Sessions are a license edition-gated feature.
   // Override any user options here that conflict with the license edition
   bool shouldLogWarning = server::options().getOverlayOption(kAuditRConsole) != kAuditRConsoleNone;
   if (core::gatekeeper::isFeatureAllowed(core::activation::EditionFeature::Auditing_RConsole, shouldLogWarning))
   {
      forwardOption(kAuditRConsole, &args);
   }
   else
   {
      forwardOption(kAuditRConsole, &args, kAuditRConsoleNone);
   }
   forwardOption(kAuditDataPath, &args);
   forwardOption(kAuditRConsoleUserLimitMonths, &args);
   forwardOption(kAuditRConsoleUserLimitMb, &args);
   forwardOption(kAuditRConsoleCompress, &args);
   forwardOption(kAuditRConsoleFormat, &args);

   shouldLogWarning = server::options().getOverlayOption(kAuditRSessions) != "0";
   if (core::gatekeeper::isFeatureAllowed(core::activation::EditionFeature::Auditing_RSessions, shouldLogWarning))
   {
      // if we are using named user licensing, we want to turn on
      // r session auditing by default, but only if the option has
      // not been explicitly disabled
      if (core::activation::users() > 0 &&
          isOptionDefault(kAuditRSessions))
      {
         forwardOption(kAuditRSessions, &args, "1");
      }
      else
      {
         forwardOption(kAuditRSessions, &args);
      }
   }
   else
   {
      forwardOption(kAuditRSessions, &args, "0");
   }
   forwardOption(kAuditRSessionsLimitMonths, &args);
   forwardOption(kAuditRSessionsLimitMb, &args);
   forwardOption(kAuditRSessionsFormat, &args);


   // Monitor and Graphite metrics are a license edition-gated feature.
   // Override any user options here that conflict with the license edition
   shouldLogWarning = server::options().getOverlayOption(kMonitorRrdEnabled) == kMonitorOptionEnabled;
   if (core::gatekeeper::isFeatureAllowed(core::activation::EditionFeature::Monitoring, shouldLogWarning))
   {
      forwardOption(kMonitorRrdEnabled, &args);

      // pass back-end dependent args
      if (server::getServerBoolOption(kMonitorRrdEnabled))
      {
         forwardOption(kMonitorRrdRrdtoolBinary, &args);
      }
   }
   else
   {
      forwardOption(kMonitorRrdEnabled, &args, kMonitorOptionDisabled);
   }

   shouldLogWarning = server::options().getOverlayOption(kMonitorGraphiteEnabled) == kMonitorOptionEnabled;
   if (core::gatekeeper::isFeatureAllowed(core::activation::EditionFeature::Graphite, shouldLogWarning))
   {
      forwardOption(kMonitorGraphiteEnabled, &args);
      if (server::getServerBoolOption(kMonitorGraphiteEnabled))
      {
         forwardOption(kMonitorGraphiteHost, &args);
         forwardOption(kMonitorGraphitePort, &args);
         forwardOption(kMonitorGraphiteClientId, &args);
      }
   }
   else
   {
      forwardOption(kMonitorGraphiteEnabled, &args, kMonitorOptionDisabled);
   }

   // pass monitor shared secret in environment
   core::system::Options environment;
   setSharedSecret(&environment);

   core::system::xdg::forwardXdgEnvVars(&environment);
   log::forwardLogOptionsEnvVars(&environment);

   // register the monitor executable with the process monitor
   FilePath monitorPath = getServerPathOption(kMonitorPath);
   processMonitor().registerProcess(monitorPath,
                                    args,
                                    environment,
                                    false);
}


} // anonymous namespace

Error initialize()
{
   // Monitoring is a license edition gated feature, but only metrics reporting.
   // See inside registerMonitorProcess() for gating checks

   // ensure data directories exist and have the right permissions
   ensureMonitorDataDirectories();

   // register the monitor process
   registerMonitorProcess();

   return Success();
}

} // namespace monitor
} // namespace server
} // namespace rstudio

