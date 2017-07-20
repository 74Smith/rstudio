/*
 * ServerSessionExec.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ServerSessionExec.hpp"

#include <core/system/FileMode.hpp>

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

   bool diagnosticsEnabled = getServerBoolOption(kRSessionDiagnosticsEnabled);
   if (diagnosticsEnabled)
   {
      pProfile->config.environment.push_back(
         std::make_pair("RSESSION_DIAGNOSTICS_ENABLED", "1"));

      // get the user-specified file override for diagnostics
      FilePath diagnosticsFile = getServerPathOption(kRSessionDiagnosticsFile);
      if (!diagnosticsFile.exists())
      {
         // if it does not exist attempt to create it
         Error fileError = diagnosticsFile.ensureFile();
         if (fileError)
         {
            // if we could not create it we will not set the environment override for it
            LOG_ERROR(fileError);
            diagnosticsFile = FilePath();
         }
         else
         {
            // if we created the file, attempt to make sure everyone can read and write to it
            // even if we cannot change the file permissions ourselves, we will trust that admin
            // that the users who need to write to it can write to it
            fileError = system::changeFileMode(diagnosticsFile, system::EveryoneReadWriteMode);
            if (fileError)
               LOG_ERROR(fileError);
         }
      }

      if (!diagnosticsFile.empty())
      {
         pProfile->config.environment.push_back(
            std::make_pair("RSESSION_DIAGNOSTICS_FILE", diagnosticsFile.absolutePath()));
      }

      // override libSegFault.so path if specified
      FilePath libSegFault = getServerPathOption(kRSessionDiagnosticsLibSegFault);
      if (!libSegFault.empty())
      {
         pProfile->config.environment.push_back(
            std::make_pair("RSESSION_DIAGNOSTICS_LIBSEGFAULT", libSegFault.absolutePath()));

         if (!libSegFault.exists())
         {
            LOG_WARNING_MESSAGE("Could not find libSegFault.so at " + libSegFault.absolutePath() +
                                ". Backtrace information may not be captured.");
         }
      }

      bool straceEnabled = getServerBoolOption(kRSessionDiagnosticsStraceEnabled);
      if (straceEnabled)
      {
         pProfile->config.environment.push_back(
            std::make_pair("RSESSION_DIAGNOSTICS_STRACE_ENABLED", "1"));
      }
   }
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
