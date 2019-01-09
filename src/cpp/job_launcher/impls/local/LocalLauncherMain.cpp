/*
 * LocalLauncherMain.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#include <core/CrashHandler.hpp>
#include <core/FileLogWriter.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/LogWriter.hpp>
#include <core/SafeConvert.hpp>
#include <core/SyslogLogWriter.hpp>
#include <core/system/PosixSystem.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <launcher/Util.hpp>

#include "Api.hpp"
#include "Constants.hpp"
#include "Options.hpp"
#include "ProcessSpawning.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::job_launcher;

namespace {

bool s_exit = false;
boost::mutex s_mutex;
boost::condition_variable s_cond;

void signalShutdown()
{
   // signal that we are ready to exit
   boost::unique_lock<boost::mutex> lock(s_mutex);
   s_exit = true;
   s_cond.notify_all();
}

void onSignal(int signal)
{
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));
   signalShutdown();
}

void onFrameworkError(const Error& error)
{
   LOG_ERROR(error);
   LOG_ERROR_MESSAGE("Received fatal error while attempting to communicate with Job Launcher Framework.");

   signalShutdown();
}

} // anonymous namespace

int main(int argc, char** argv)
{
   // initialize system log so we capture all errors including ones which occur reading the config file
   initializeSystemLog("rstudio-local-launcher", kLogLevelInfo);

   // turn on stderr logging while we handle options parsing
   // this ensures that any configuration-related error information
   // is delivered to the job launcher service so the user can see it
   // afterwards, we will disable it to continue logging to syslog
   setLogToStderr(true);

   // read program options
   impls::local::Options& options = impls::local::options();
   std::ostringstream osWarnings;
   ProgramStatus status = options.read(argc, argv, osWarnings) ;
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status.exitCode() ;

   // disable stderr logging and just log to syslog now
   setLogToStderr(false);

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

   boost::shared_ptr<impls::FrameworkCommunicator> comms(
            new impls::FrameworkCommunicator(options.heartbeatIntervalSeconds(),
                                             options.threadPoolSize(),
                                             onFrameworkError));

   // register signal handlers
   boost::asio::signal_set signalSet(comms->ioService());
   signalSet.add(SIGINT);
   signalSet.add(SIGTERM);
   signalSet.async_wait(boost::bind(&onSignal, _2));

   // ignore SIGPIPE
   error = ignoreSignal(SigPipe);
   if (error)
      LOG_ERROR(error);

   if (!options.unprivilegedMode())
   {
      // give up root privilige if requested
      std::string runAsUser = options.serverUser();
      if (!runAsUser.empty())
      {
         // drop root priv
         Error error = temporarilyDropPriv(runAsUser);
         if (error)
            return exitFailure(error, ERROR_LOCATION);
      }
   }

   // initialize debug logging if requested
   if (options.enableDebugLogging())
   {
      addLogWriter(boost::shared_ptr<LogWriter>(
                      new FileLogWriter("rstudio-local-launcher",
                                        kLogLevelDebug,
                                        options.scratchPath())));
   }

   // catch unhandled exceptions
   error = crash_handler::initialize();
   if (error)
      LOG_ERROR(error);

   // create a process supervisor to use for launching jobs
   rstudio::core::system::AsioProcessSupervisor supervisor(comms->ioService());

   // initialize api to process requests from launcher framework
   boost::shared_ptr<impls::local::Api> api(new impls::local::Api(
                                               options.scratchPath(),
                                               options.saveUnspecifiedOutput(),
                                               boost::posix_time::hours(options.jobExpiryHours()),
                                               boost::posix_time::hours(1), comms, supervisor));
   error = api->init();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // ensure that we can dump if something goes wrong
   error = rstudio::core::system::enableCoreDumps();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // initialize process spawning operations
   rstudio::job_launcher::impls::local::process_spawning::setRsandboxPath(options.rsandboxPath());
   rstudio::job_launcher::impls::local::process_spawning::setUnprivilegedMode(options.unprivilegedMode());

   // start communication with Job Launcher framework
   error = comms->start();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // wait for exit signal
   boost::unique_lock<boost::mutex> lock(s_mutex);
   if (!s_exit)
      s_cond.wait(lock, [&]{return s_exit;});

   // stop communicator before exiting process
   LOG_INFO_MESSAGE("Stopping plugin...");
   comms->stop();
   comms->waitForExit();

   if (!options.unprivilegedMode())
   {
      error = restorePriv();
      if (error)
         LOG_ERROR(error);
   }

   // kill all child processes, but don't bother waiting for them to exit
   supervisor.terminateAll(true);

   return EXIT_SUCCESS;
}
