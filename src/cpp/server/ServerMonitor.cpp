/*
 * ServerMonitor.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include <core/Error.hpp>
#include <core/FilePath.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessMonitor.hpp>

using namespace core;

namespace server {
namespace monitor {

namespace {

void forwardOption(const std::string& option, std::vector<std::string>* pArgs)
{
   pArgs->push_back("--" + option);
   pArgs->push_back(server::options().getOverlayOption(option));
}

} // anonymous namespace

Error initialize()
{
   // pass monitor args
   std::vector<std::string> args;

   forwardOption(kMonitorStderrEnabled, &args);
   forwardOption(kMonitorRrdEnabled, &args);
   forwardOption(kMonitorGraphiteEnabled, &args);
   args.push_back("--" kMonitorIntervalSeconds);
   args.push_back(
      safe_convert::numberToString(server::options().monitorIntervalSeconds()));

   // pass back-end dependent args
   if (server::getServerBoolOption(kMonitorRrdEnabled))
   {
      forwardOption(kMonitorRrdPath, &args);
      forwardOption(kMonitorRrdRrdtoolBinary, &args);
   }
   if (server::getServerBoolOption(kMonitorGraphiteEnabled))
   {
      forwardOption(kMonitorGraphiteHost, &args);
      forwardOption(kMonitorGraphitePort, &args);
   }

   // pass monitor shared secret in environment
   core::system::Options environment;
   environment.push_back(std::make_pair(
                            kMonitorSharedSecretEnvVar,
                            server::options().monitorSharedSecret()));

   // register the admin executable with the process monitor
   FilePath monitorPath = getServerPathOption(kMonitorPath);
   processMonitor().registerProcess(monitorPath,
                                    args,
                                    environment,
                                    false);

   return Success();
}

} // namespace monitor
} // namespace server

