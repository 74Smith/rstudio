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


Error initialize()
{
   // pass monitor shared secret in environment
   core::system::Options environment;
   environment.push_back(std::make_pair(
                            kMonitorSharedSecretEnvVar,
                            server::options().monitorSharedSecret()));

   // register the admin executable with the process monitor
   FilePath monitorPath = getServerPathOption(kMonitorPath);
   processMonitor().registerProcess(monitorPath,
                                    std::vector<std::string>(),
                                    environment,
                                    false);

   return Success();
}

} // namespace monitor
} // namespace server

