/*
 * LauncherMain.hpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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



#include <iostream>
#include <stdio.h>

#include <boost/make_shared.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/System.hpp>
#include <core/system/PAMSession.hpp>
#include <core/system/PosixChildProcessTracker.hpp>

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include <monitor/MonitorClient.hpp>

#include <session/SessionProcessConfigFilter.hpp>

#include "LauncherServer.hpp"
#include "LauncherOptions.hpp"

#include "launcher-config.h"

#define EX_FORCE 101 // also defined in RSession.hpp

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::launcher;

using rstudio::core::system::PAMSession;

namespace {

const char * const kProgramIdentity = "rserver-launcher";

// utility to execute a priviliged operation
void executePrivileged(boost::function<void()> func)
{
   using namespace rstudio::core::system;
   Error error = restorePriv();
   if (error)
      LOG_ERROR(error);

   func();

   error = temporarilyDropPriv(rstudio::launcher::options().serverUser());
   if (error)
      LOG_ERROR(error);
}

void onSessionExit(int exitStatus,
                   boost::shared_ptr<PAMSession> pPAM)
{
   // close the session if dictated by our options or if the session exited
   // due to SIGUSR2 (the signal we use for force-suspend)
   if (options().pamSessionsClose() || (exitStatus == EX_FORCE))
   {
      boost::function<void()> closePAM = boost::bind(&PAMSession::close, pPAM);
      executePrivileged(closePAM);
   }
}

std::vector<core::r_util::RVersion> readRVersions()
{
   std::vector<r_util::RVersion> versions;

   FilePath versionsPath = options().rVersionsPath();
   if (!versionsPath.empty())
   {
      Error error = r_util::validatedReadRVersionsFromFile(versionsPath,
                                                           &versions);
      if (error)
         LOG_ERROR(error);
   }

   return versions;
}

void launchSession(r_util::SessionLaunchProfile& profile,
      const std::vector<core::r_util::RVersion>& rVersions,
      rstudio::core::system::ChildProcessTracker* pChildTracker)
{
   // initiate a PAM session -- create as shared_ptr so that we
   // can bind it into the child process exit handler
   boost::shared_ptr<PAMSession> pPAM =
         boost::make_shared<PAMSession>(options().pamProfile(),
                                        false,
                                        options().pamSessionsClose());

   // login (assume priv first)
   executePrivileged(boost::bind(&PAMSession::login, pPAM,
                                 profile.context.username, profile.password));
   if (pPAM->status() != PAM_SUCCESS)
      return;

   // append PAM environment to config
   for (core::system::Options::const_iterator
          it = pPAM->environment().begin();
          it != pPAM->environment().end();
          ++it)
   {
      core::system::setenv(&profile.config.environment, it->first, it->second);
   }

   // add process config filter if we aren't in development mode
   core::system::ProcessConfigFilter processConfigFilter;
   processConfigFilter = session::processConfigFilter(rVersions,
                                                options().projectSharingEnabled(),
                                                options().sharedStoragePath());

   // launch the process
   PidType pid = -1;
   Error error = core::system::launchChildProcess(
                                profile.executablePath,
                                pPAM->user(),
                                profile.config,
                                processConfigFilter,
                                &pid);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // track process and hookup onSessionExit handler
   pChildTracker->addProcess(pid, boost::bind(onSessionExit, _2, pPAM));
}

} // anonymous namespace


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      initializeSystemLog(kProgramIdentity, core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // must have priv to run
      if (!core::system::realUserIsRoot())
      {
         LOG_ERROR_MESSAGE("Must run rserver-launcher as root");
         return EXIT_FAILURE;
      }

      // restrict core dumps (shared secret in memory)
      error = core::system::restrictCoreDumps();
      if (error)
         LOG_ERROR(error);

      // read options
      Options& options = launcher::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // drop priv
      error = core::system::temporarilyDropPriv(options.serverUser());
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // create a child process tracker
      using namespace core::system;
      ChildProcessTracker childTracker;

      // setup event service
      launcher::Server server(
          boost::bind(launchSession, _1, readRVersions(), &childTracker),
          boost::bind(&ChildProcessTracker::notifySIGCHILD, &childTracker));

      // register async log handler
      monitor::initializeMonitorClient(kMonitorSocketPath,
                                       options.monitorSharedSecret(),
                                       server.ioService());
      core::system::addLogWriter(monitor::client().createLogWriter(
                                                            kProgramIdentity));

      // run single threaded HTTP server
      error = server.run();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

