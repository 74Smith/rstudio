/*
 * SlurmLauncherMain.cpp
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

#include <core/system/PosixProcess.hpp>
#include <core/system/PosixSystem.hpp>

#include <impls/EntryPoint.hpp>
#include <impls/FrameworkCommunicator.hpp>
#include <impls/ProcessSpawning.hpp>

#include "Api.hpp"
#include "Options.hpp"
#include "UserProfiles.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::job_launcher;

int main(int argc, char** argv)
{
   impls::slurm::Options& options = impls::slurm::options();
   boost::shared_ptr<impls::FrameworkCommunicator> comms;
   ProgramStatus status = impls::entry_point::initialize(
    argc,
    argv,
    "rstudio-slurm-launcher",
    &options,
    comms);

   if (status.exit())
   {
      return status.exitCode();
   }

   if (!realUserIsRoot() && !options.unprivileged())
   {
      // we require root privilege since we have a dependency on rsandbox which requires root to run
      return exitFailure("Slurm launcher requires root privilege to run", ERROR_LOCATION);
   }

   // Restore effective root privilege
   // this primes us to be able to effectively change users later
   // this is necessary because the dropPriv and restorePriv functions maintain state and expect the effective user to start as root - in this case, our effective user
   // is whatever the launcher framework launched as us, so we need to set it to root first before using the other privilege
   bool rootRestored = true;
   Error error = restoreRoot();
   if (error && !options.unprivileged())
      return exitFailure(error, ERROR_LOCATION);
   else if (error)
   {
      rootRestored = false;
      log::logErrorAsDebug(error);
      log::logInfoMessage("Unable to restore root privileges - running in unprivileged single-user mode");
   }

   if (rootRestored)
   {
      error = temporarilyDropPriv(options.serverUser());
      if (error)
         return exitFailure(error, ERROR_LOCATION);
   }

   // create a process supervisor to use for launching jobs.
   AsioProcessSupervisor supervisor(comms->ioService());

   // load user profiles
    boost::shared_ptr<impls::slurm::UserProfiles> pProfiles =
          boost::make_shared<impls::slurm::UserProfiles>();
    error = pProfiles->load(options.profileConfig());
    if (error)
    {
       LOG_ERROR(error);
       return EXIT_FAILURE;
    }

   // initialize api to process requests from launcher framework
   boost::shared_ptr<impls::slurm::Api> api(
      new impls::slurm::Api(supervisor,
                            boost::posix_time::hours(options.jobExpiryHours()),
                            boost::posix_time::hours(1),
                            pProfiles,
                            comms));

   // initialize process spawning operations
   impls::process_spawning::setRsandboxPath(options.rsandboxPath());
   impls::process_spawning::setUnprivilegedMode(options.unprivileged());

   int exitCode = impls::entry_point::run(api, comms);

   if (rootRestored)
   {
      // Elevate to root in order to be able to terminate processes belonging to other users.
      error = restorePriv();
      if (error)
         LOG_ERROR(error);
   }

   supervisor.terminateAll(true);

   return exitCode;
}
