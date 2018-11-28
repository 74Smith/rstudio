/*
 * SlurmLauncherMain.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <impls/FrameworkCommunicator.hpp>
#include <impls/EntryPoint.hpp>

#include "Api.hpp"
#include "Options.hpp"
#include "UserProfiles.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::job_launcher;

int main(int argc, char** argv)
{
   if (!realUserIsRoot())
   {
      // we require root privilege since we have a dependency on rsandbox which requires root to run
      return exitFailure("Slurm launcher requires root privilege to run", ERROR_LOCATION);
   }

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

   // create a process supervisor to use for launching jobs.
   AsioProcessSupervisor supervisor(comms->ioService());

   // load user profiles
    boost::shared_ptr<impls::slurm::UserProfiles> pProfiles =
          boost::make_shared<impls::slurm::UserProfiles>(supervisor);
    Error error = pProfiles->load(options.profileConfig());
    if (error)
    {
       LOG_ERROR(error);
       return EXIT_FAILURE;
    }

   // initialize api to process requests from launcher framework
   boost::shared_ptr<impls::slurm::Api> api(new impls::slurm::Api(supervisor, pProfiles, comms));

   int exitCode = impls::entry_point::run(api, comms);

   supervisor.terminateAll(true);

   return exitCode;
}
