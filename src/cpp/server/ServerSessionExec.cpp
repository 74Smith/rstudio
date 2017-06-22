/*
 * ServerSessionExec.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ServerSessionExec.hpp"

#include <server/ServerOptionsOverlay.hpp>

#include <server/ServerSessionManager.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace session_exec {

namespace {

void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   std::string execCommand = getServerStringOption(kRSessionExecCommand);
   if (!execCommand.empty())
   {
      pProfile->config.environment.push_back(
         std::make_pair("RSESSION_EXEC_COMMAND", execCommand));
   }

   std::string profileOptions;

   bool noProfile = getServerBoolOption(kRSessionNoProfile);
   if (noProfile)
      profileOptions += "--noprofile --norc";

   pProfile->config.environment.push_back(
      std::make_pair("RSESSION_PROFILE_OPTIONS", profileOptions));
}

} // anonymous namespace


Error initialize()
{
   sessionManager().addSessionLaunchProfileFilter(sessionProfileFilter);
   return Success();
}

} // namespace session_exec
} // namespace server
} // namespace rstudio
