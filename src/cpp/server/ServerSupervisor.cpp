/*
 * ServerSupervisor.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "ServerSupervisor.hpp"

#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "ServerSessionProxy.hpp"

using namespace core;

namespace server {
namespace supervisor {

namespace {



} // anonymous namespace

Error initialize()
{
   // only use the supervisor when pam sessions are enabled
   bool pamSessionsEnabled = getServerBoolOption(kAuthPamSessionsEnabled);
   if (pamSessionsEnabled)
   {
      // launching sessions now requires auth -- this is so we can
      // capture the password in close proximity to when we we
      // will replay it into the pam auth pipeline
      session_proxy::setSessionLaunchRequiresAuth(true);

      // install a custom handler


      // register the supervisor executable with the process monitor
      FilePath supervisorPath = getServerPathOption(kSupervisorPath);
      processMonitor().registerProcess(supervisorPath,
                                       std::vector<std::string>(),
                                       core::system::Options(),
                                       true);


   }

   return Success();
}

} // namespace supervisor
} // namespace server

