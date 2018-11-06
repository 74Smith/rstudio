/*
 * LocalLauncherMain.cpp
 *
 * Copyright (C) 2017-18-18 by RStudio, Inc.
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

#include <boost/asio.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/MainUtils.hpp>

#include "Api.hpp"
#include "Constants.hpp"
#include "Options.hpp"
#include "ProcessSpawning.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::job_launcher;

int main(int argc, char** argv)
{
   impls::local::Options& options = impls::local::options();
   boost::shared_ptr<impls::FrameworkCommunicator> comms;
   int initResult = impls::main_utils::initialize(
      argc,
      argv,
      "rstudio-local-launcher",
      &options,
      comms);

   if (EXIT_SUCCESS != initResult)
   {
      return initResult;
   }

   if (!realUserIsRoot() &&
       !options.unprivilegedMode())
   {
      // we require root privilege since we have a dependency on rsandbox which require root to run
      // however, this is not required in "unprivileged mode", as we bypass rsandbox completely
      return exitFailure("Local launcher requires root privilege to run", ERROR_LOCATION);
   }

   if (!options.unprivilegedMode())
   {
      // restore effective root privilege
      // this primes us to be able to effectively change users later
      // this is necessary because the dropPriv and restorePriv functions maintain state
      // and expect the effective user to start as root - in this case, our effective user
      // is whatever the launcher framework launched as us, so we need to set it to root first
      // before using the other privilege functions
      Error error = restoreRoot();
      if (error)
         return exitFailure(error, ERROR_LOCATION);
   }

   // initialize secure cookie
   Error error = http::secure_cookie::initialize(options.secureCookieKeyFile());
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   if (!options.unprivilegedMode())
   {
      // give up root privilige if requested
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
   rstudio::core::system::AsioProcessSupervisor supervisor(comms->ioService());

   // initialize api to process requests from launcher framework
   boost::shared_ptr<impls::local::Api> api(new impls::local::Api(
                                               options.scratchPath(),
                                               options.saveUnspecifiedOutput(),
                                               boost::posix_time::hours(options.jobExpiryHours()),
                                               boost::posix_time::hours(1), comms, supervisor));

   // initialize process spawning operations
   rstudio::job_launcher::impls::local::process_spawning::setRsandboxPath(options.rsandboxPath());
   rstudio::job_launcher::impls::local::process_spawning::setUnprivilegedMode(options.unprivilegedMode());

   int exitCode = impls::main_utils::run(api, comms);

   if (!options.unprivilegedMode())
   {
      error = restorePriv();
      if (error)
         LOG_ERROR(error);
   }

   // kill all child processes, but don't bother waiting for them to exit
   supervisor.terminateAll(true);

   return exitCode;
}
