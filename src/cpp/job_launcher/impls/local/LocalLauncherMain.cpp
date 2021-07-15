/*
 * LocalLauncherMain.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <core/system/FileMonitor.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <impls/Constants.hpp>
#include <impls/FrameworkCommunicator.hpp>
#include <impls/EntryPoint.hpp>
#include <impls/ProcessSpawning.hpp>

#include "Api.hpp"
#include "Options.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::job_launcher;

Error getHostname(std::string* pHostname)
{
   char hostname[HOST_NAME_MAX + 1];

   int res = gethostname(hostname, HOST_NAME_MAX + 1);
   if (res != 0)
      return systemError(errno, ERROR_LOCATION);

   *pHostname = std::string(hostname);
   return Success();
}

int main(int argc, char** argv)
{
   // get the host name - this is needed for running in a load balanced context
   // so that each local plugin instance can differentiate itself from instances
   // running on other nodes
   std::string hostname;
   Error error = getHostname(&hostname);
   if (error)
   {
      std::cerr << "Could not get host name - ensure the system host name is set up" << std::endl;
      return EXIT_FAILURE;
   }

   impls::local::Options& options = impls::local::options();
   boost::shared_ptr<impls::FrameworkCommunicator> comms;
   ProgramStatus status = impls::entry_point::initialize(
      argc,
      argv,
      "rstudio-local-launcher-" + hostname,
      &options,
      comms);

   if (status.exit())
   {
      return status.exitCode();
   }

   if (!realUserIsRoot() &&
       !options.unprivilegedMode())
   {
      // we require root privilege since we have a dependency on rsandbox which require root to run
      // however, this is not required in "unprivileged mode", as we bypass rsandbox completely
      return exitFailure("Local launcher requires root privilege to run", ERROR_LOCATION);
   }

   // restore effective root privilege
   // this primes us to be able to effectively change users later
   // this is necessary because the dropPriv and restorePriv functions maintain state
   // and expect the effective user to start as root - in this case, our effective user
   // is whatever the launcher framework launched us as, so we need to set it to root first
   // before using the other privilege functions
   bool rootRestored = true;
   error = restoreRoot();
   if (error && !options.unprivilegedMode())
      return exitFailure(error, ERROR_LOCATION);
   else if (error)
   {
      rootRestored = false;
      log::logErrorAsDebug(error);
      log::logInfoMessage("Unable to restore root privileges - running in unprivileged single-user mode");
   }

   // initialize secure cookie
   error = http::secure_cookie::initialize(options.secureCookieKeyFile());
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   if (rootRestored)
   {
      // fix up directory owner for specific folders to ensure server user is the owner
      FilePath rootJobsDir = options.scratchPath().completeChildPath("jobs");
      FilePath jobsDir = rootJobsDir.completeChildPath(hostname);
      FilePath commandsDir = options.scratchPath().completeChildPath("commands");
      FilePath outputDir = options.scratchPath().completeChildPath("output");

      system::User serverUser;
      error = system::User::getUserFromIdentifier(options.serverUser(), serverUser);
      if (error)
         return exitFailure(error, ERROR_LOCATION);

      if (rootJobsDir.exists())
      {
         error = rootJobsDir.changeOwnership(serverUser);
         if (error)
         {
            error.addProperty("description",
                              "Could not change owner for path " + rootJobsDir.getAbsolutePath() +
                                 ". Is root squash enabled?");
            LOG_ERROR(error);
         }
      }

      if (jobsDir.exists())
      {
         error = jobsDir.changeOwnership(serverUser, true);
         if (error)
         {
            error.addProperty("description",
                              "Could not change owner for path " + jobsDir.getAbsolutePath() +
                                 ". Is root squash enabled?");
            LOG_ERROR(error);
         }
      }

      if (commandsDir.exists())
      {
         error = commandsDir.changeOwnership(serverUser, true);
         if (error)
         {
            error.addProperty("description",
                              "Could not change owner for path " + commandsDir.getAbsolutePath() +
                                 ". Is root squash enabled?");
            LOG_ERROR(error);
         }
      }

      if (outputDir.exists())
      {
         error = outputDir.changeOwnership(serverUser);
         if (error)
         {
            error.addProperty("description",
                              "Could not change owner for path " + outputDir.getAbsolutePath() +
                                 ". Is root squash enabled?");
            LOG_ERROR(error);
         }
      }

      // give up root privilege if requested
      const std::string& runAsUser = options.serverUser();
      if (!runAsUser.empty())
      {
         // drop root priv
         error = temporarilyDropPriv(runAsUser);
         if (error)
            return exitFailure(error, ERROR_LOCATION);
      }
   }

   // create a process supervisor to use for launching jobs
   AsioProcessSupervisor supervisor(comms->ioService());

   // enable file monitor
   file_monitor::initialize();

   // initialize api to process requests from launcher framework
   boost::shared_ptr<impls::local::Api> api(new impls::local::Api(
                                               options.pluginName(),
                                               hostname,
                                               options.scratchPath(),
                                               options.saveUnspecifiedOutput(),
                                               boost::posix_time::hours(options.jobExpiryHours()),
                                               boost::posix_time::hours(1),
                                               comms,
                                               supervisor,
                                               options.nodeConnectionTimeout(),
                                               options.streamIdleTimeout()));

   // initialize process spawning operations
   impls::process_spawning::setRsandboxPath(options.rsandboxPath());
   impls::process_spawning::setUnprivilegedMode(options.unprivilegedMode());

   int exitCode = impls::entry_point::run(api, comms);

   if (rootRestored)
   {
      error = restorePriv();
      if (error)
         LOG_ERROR(error);
   }

   // kill all child processes, but don't bother waiting for them to exit
   supervisor.terminateAll(true);

   // stop file monitoring
   file_monitor::stop();

   return exitCode;
}
