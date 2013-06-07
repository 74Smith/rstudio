/*
 * ServerMonitor.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "ServerMonitor.hpp"

#include <core/Error.hpp>
#include <core/FilePath.hpp>

#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/FileMode.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessMonitor.hpp>

#include "monitor/MonitorConstants.hpp"

#include <unistd.h>

using namespace core;

namespace server {
namespace monitor {

namespace {

void ensureRRDPath()
{
   // ensure rrd path is created and change it's owner if necessary
   FilePath rrdPath = getServerPathOption(kMonitorRrdPath);
   Error error = rrdPath.ensureDirectory();
   if (error)
      LOG_ERROR(error);

#ifndef __APPLE__
   if (core::system::effectiveUserIsRoot())
   {
      using namespace core::system::user;
      User user;
      Error error = userFromUsername(server::options().serverUser(), &user);
      if (!error)
      {
         // change owner
         std::string path = rrdPath.absolutePath();
         int res = ::chown(path.c_str(), user.userId, user.groupId);
         if (res == -1)
         {
            Error error = systemError(errno, ERROR_LOCATION);
            error.addProperty("rrd-path", path);
            LOG_ERROR(error);
         }

         // change permissions to owner read/write
         using namespace core::system;
         Error error = core::system::changeFileMode(rrdPath,
                                                    UserReadWriteMode,
                                                    true);
         if (error)
         {
            error.addProperty("rrd-path", rrdPath);
            LOG_ERROR(error);
         }
      }
      else
      {
         LOG_ERROR(error);
      }
   }
#endif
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
   args.push_back(kMonitorDefaultSocketPath);

   forwardOption(kMonitorStderrEnabled, &args);
   forwardOption(kMonitorRrdEnabled, &args);
   forwardOption(kMonitorGraphiteEnabled, &args);
   args.push_back("--" kMonitorIntervalSeconds);
   args.push_back(monitorInterval());

   // pass back-end dependent args
   if (server::getServerBoolOption(kMonitorRrdEnabled))
   {
      forwardOption(kMonitorRrdPath, &args);
      forwardOption(kMonitorRrdArchiveDays, &args);
      forwardOption(kMonitorRrdRrdtoolBinary, &args);
   }
   if (server::getServerBoolOption(kMonitorGraphiteEnabled))
   {
      forwardOption(kMonitorGraphiteHost, &args);
      forwardOption(kMonitorGraphitePort, &args);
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

void registerMetricsProcess()
{
   // pass metrics args
   std::vector<std::string> args;

   args.push_back("--monitor-socket");
   args.push_back(kMonitorDefaultSocketPath);

   args.push_back("--monitor-interval");
   args.push_back(monitorInterval());

   // pass monitor shared secret in environment
   core::system::Options environment;
   setSharedSecret(&environment);

   FilePath metricsPath = getServerPathOption(kMetricsPath);
   processMonitor().registerProcess(metricsPath.childPath("rserver-metrics"),
                                    args,
                                    environment,
                                    false);
}

} // anonymous namespace

Error initialize()
{
   // ensure the rrd path exists and has the right permissions
   ensureRRDPath();

   // register the monitor process
   registerMonitorProcess();

   // register the metrics process
   registerMetricsProcess();

   return Success();
}

} // namespace monitor
} // namespace server

