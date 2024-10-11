/*
 * WorkspacesMain.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include <unistd.h>

#include <shared_core/Error.hpp>

#include <core/CrashHandler.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>
#include <core/SocketRpc.hpp>

#include <core/system/System.hpp>
#include <core/system/FileMonitor.hpp>

#include <core/r_util/REnvironment.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

#include <monitor/MonitorClient.hpp>

#include <session/SessionRouteLock.hpp>
#include <session/SessionWorkspaces.hpp>

#include <boost/scope_exit.hpp>

#include "WorkspacesOptions.hpp"
#include "WorkspacesServer.hpp"
#include "WorkspacesHome.hpp"

using namespace rstudio;
using namespace rstudio::core;
using namespace session::workspaces;


namespace {

void cleanupLocks(session::SessionRouteLock* pRouteLock)
{
   Error error = pRouteLock->removeRoute();
   if (error)
      LOG_ERROR(error);

   FileLock::cleanUp();
}

} // anonymous namespace

int main(int argc, char * const argv[]) 
{
   try
   {
      // initialize log
      std::string programId = "rworkspaces-" + core::system::username();
      core::log::setProgramId(programId);
      core::system::initializeLog(programId,
                                  core::log::LogLevel::WARN,
                                  core::system::xdg::userLogDir(),
                                  true); // force log dir to be under user's home directory

      LOG_DEBUG_MESSAGE("Starting workspaces process: " + programId + " pid: " + std::to_string(::getpid()));

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // catch unhandled exceptions
      error = core::crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      // ensure LANG
      r_util::ensureLang();

      // read program options 
      Options& options = session::workspaces::options();
      ProgramStatus status = options.read(argc, argv); 
      if ( status.exit() )
         return status.exitCode();

      // initialize locks (cleaned up above)
      FileLock::initialize();
            
      // acquire session lock
      session::SessionRouteLock routeLock(
                        options.userScratchPath(),
                        session::workspaces::workspacesSessionScope());

      // When set, use previous logic that only allowed only one rworkspaces at a time
      // in the cluster. Remove after verifying no bad side effects
      if (core::system::getenv("PWB_LOAD_BALANCE_WORKSPACES") == "true")
      {
         // acquire the session lock
         error = routeLock.acquire();
         if (error)
         {
            // Don't use cleanupLocks to remove the lock here since it is owned by another process
            FileLock::cleanUp();
            LOG_DEBUG_MESSAGE("Exiting - another rworkspaces was just started on another node: " +
                              session::routeToString(session::sessionRoute()));
            return core::system::exitFailure(error, ERROR_LOCATION);
         }

         // verify route
         error = routeLock.verifyRoute();
         if (error)
         {
            cleanupLocks(&routeLock);
            LOG_DEBUG_MESSAGE("Exiting - route verify failed: " +
                              session::routeToString(session::sessionRoute()));
            return core::system::exitFailure(error, ERROR_LOCATION);
         }
         LOG_DEBUG_MESSAGE("Acquired lock with session route: " + session::routeToString(session::sessionRoute()));
      }
      else
         LOG_DEBUG_MESSAGE("Not load balancing rworkspaces: " + session::routeToString(session::sessionRoute()));

      // Initialize socket RPCs.
      error = socket_rpc::initializeSecret(options.rpcSharedSecret());
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // initialize http server
      error = server().init();
      if (error)
      {
         cleanupLocks(&routeLock);
         LOG_ERROR(error);
         return core::system::exitFailure(error, ERROR_LOCATION);
      }

      // register log handler
      monitor::initializeMonitorClient(core::system::getenv(kMonitorSocketPathEnvVar),
                                       options.monitorSharedSecret(),
                                       server().ioService());
      core::log::addLogDestination(
         monitor::client().createLogDestination(core::system::generateShortenedUuid(), core::log::LogLevel::WARN, options.programIdentity()));

      // ensure we aren't being started as a low (priviliged) account
      if (core::system::currentUserIsPrivilleged(options.minimumUserId()))
      {
         cleanupLocks(&routeLock);
         Error error = systemError(boost::system::errc::permission_denied,
                                   ERROR_LOCATION);
         return core::system::exitFailure(error, ERROR_LOCATION);
      }

      // start the file monitor and schedule a check for changes
      core::system::file_monitor::initialize();
      server().addScheduledCommand(
         core::system::file_monitor::checkForChangesCommand(
                                 boost::posix_time::milliseconds(200))
      );

      // initialize workspaces home (allows it to schedule commands
      // before the http server starts)
      session::workspaces::home::initialize();

      // run the http server -- bind the removal of the route lock to
      // right before the http server stops. this will eliminate race
      // conditions where the stopping of the http server causes a new
      // rworkspaces process to spark up, and it gets back into
      // rworkspaces before we can remove our route file
      error = server().run(boost::bind(cleanupLocks, &routeLock));
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}

