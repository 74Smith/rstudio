/*
 * ServerMonitor.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "ServerMonitor.hpp"

#include <core/activation/Activation.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>

#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/FileMode.hpp>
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

namespace rstudio {
namespace server {
namespace monitor {

namespace {

void changeOwnerToServerUser(const FilePath& filePath,
                             const core::system::User& user,
                             core::system::FileMode mode)
{
   // change owner
   std::string path = filePath.getAbsolutePath();
   int res = ::chown(path.c_str(), user.getUserId(), user.getGroupId());
   if (res == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      error.addProperty("path", path);
      LOG_ERROR(error);
   }

   // change permissions
   Error error = core::system::changeFileMode(filePath, mode);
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
      using core::system::User;
      User user;
      Error error = User::getUserFromIdentifier(server::options().serverUser(), user);
      if (!error)
      {
         changeOwnerToServerUser(dataPath,
                                 user,
                                 core::system::UserReadWriteExecuteMode);
      }
      else
      {
         LOG_ERROR(error);
      }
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
      using core::system::User;
      User user;
      Error error = User::getUserFromIdentifier(server::options().serverUser(), user);
      if (!error)
      {
         std::vector<FilePath> rrdFiles;
         error = rrdPath.getChildren(rrdFiles);
         if (!error)
         {
            std::for_each(rrdFiles.begin(),
                          rrdFiles.end(),
                          boost::bind(changeOwnerToServerUser,
                             _1, user, core::system::UserReadWriteMode));
         }
         else
         {
            LOG_ERROR(error);
         }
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

   args.push_back("--" kMonitorDomainSocket);
   args.push_back(monitorSocketPath().getAbsolutePath());
   forwardOption(kMonitorDataPath, &args);
   args.push_back("--" kMonitorRStudioSessionMetrics);
   args.push_back("1");
   forwardOption(kMonitorStderrEnabled, &args);
   forwardOption(kMonitorRrdEnabled, &args);
   forwardOption(kMonitorGraphiteEnabled, &args);
   args.push_back("--" kMonitorIntervalSeconds);
   args.push_back(monitorInterval());
   forwardOption(kAuditDataPath, &args);
   forwardOption(kAuditRConsole, &args);
   forwardOption(kAuditRConsoleUserLimitMonths, &args);
   forwardOption(kAuditRConsoleUserLimitMb, &args);
   forwardOption(kAuditRConsoleCompress, &args);
   forwardOption(kAuditRConsoleFormat, &args);

   // if we are using named user licensing, we want to turn on
   // r session auditing by default, but only if the option has
   // not been explicitly disabled
   if (core::activation::users() > 0 &&
       isOptionDefault(kAuditRSessions))
   {
      args.push_back("--" kAuditRSessions);
      args.push_back("1");
   }
   else
   {
      forwardOption(kAuditRSessions, &args);
   }

   forwardOption(kAuditRSessionsLimitMonths, &args);
   forwardOption(kAuditRSessionsLimitMb, &args);
   forwardOption(kAuditRSessionsFormat, &args);

   // pass back-end dependent args
   if (server::getServerBoolOption(kMonitorRrdEnabled))
   {
      forwardOption(kMonitorRrdRrdtoolBinary, &args);
   }
   if (server::getServerBoolOption(kMonitorGraphiteEnabled))
   {
      forwardOption(kMonitorGraphiteHost, &args);
      forwardOption(kMonitorGraphitePort, &args);
      forwardOption(kMonitorGraphiteClientId, &args);
   }

   // pass monitor shared secret in environment
   core::system::Options environment;
   setSharedSecret(&environment);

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
   // ensure data directories exist and have the right permissions
   ensureMonitorDataDirectories();

   // register the monitor process
   registerMonitorProcess();

   return Success();
}

} // namespace monitor
} // namespace server
} // namespace rstudio

