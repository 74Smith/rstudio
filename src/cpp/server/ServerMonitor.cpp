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

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessMonitor.hpp>

using namespace core;

namespace server {
namespace monitor {


Error initialize()
{
   // register the admin executable with the process monitor
   FilePath monitorPath = getServerPathOption(kMonitorPath);
   processMonitor().registerProcess(monitorPath,
                                    std::vector<std::string>(),
                                    core::system::Options(),
                                    false);

   return Success();
}

} // namespace monitor
} // namespace server

