/*
 * LocalSpawnerMain.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <core/FileLogWriter.hpp>
#include <core/LogWriter.hpp>
#include <core/SafeConvert.hpp>
#include <core/SyslogLogWriter.hpp>
#include <core/system/PosixSystem.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/ProcessSupervisor.hpp>
#include <spawner/Util.hpp>

#include "Api.hpp"
#include "Options.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::spawner;

namespace {

boost::shared_ptr<impls::FrameworkCommunicator> s_communicator;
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
   LOG_ERROR_MESSAGE("Received fatal error while attempting to communicate with Job Spawner Framework.");

   signalShutdown();
}

} // anonymous namespace

namespace rstudio {
namespace spawner {
namespace impls {

boost::shared_ptr<impls::FrameworkCommunicator> frameworkCommunicator()
{
   if (!s_communicator)
   {
      impls::local::Options& options = impls::local::options();
      s_communicator.reset(new impls::FrameworkCommunicator(options.threadPoolSize(),
                                                            onFrameworkError));
   }

   return s_communicator;
}

} // namespace impls
} // namespace spawner
} // namespace rstudio

int main(int argc, char** argv)
{
   // initialize system log so we capture all errors including ones which occur reading the config file
   addLogWriter(boost::shared_ptr<LogWriter>(
                   new SyslogLogWriter("rstudio-local-spawner", kLogLevelInfo)));

   // read program options
   impls::local::Options& options = impls::local::options();
   std::ostringstream osWarnings;
   ProgramStatus status = options.read(argc, argv, osWarnings) ;
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status.exitCode() ;

   if (realUserIsRoot())
   {
      // restore effective root privilege
      // this primes us to be able to effectively change users later
      // this is necessary because the dropPriv and restorePriv functions maintain state
      // and expect the effective user to start as root - in this case, our effective user
      // is whatever the spawner framework launched as us, so we need to set it to root first
      // before using the other privilege functions
      Error error = restoreRoot();
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // give up root privilige if requested
      std::string runAsUser = options.serverUser();
      if (runAsUser != "root")
      {
         // drop root priv
         Error error = temporarilyDropPriv(runAsUser);
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
   }

   // initialize debug logging if requested
   if (options.enableDebugLogging())
   {
      addLogWriter(boost::shared_ptr<LogWriter>(
                      new FileLogWriter("rstudio-local-spawner",
                                        kLogLevelDebug,
                                        options.scratchPath())));
      rstudio::spawner::util::enableDebugLogging(true);
   }

   // ensure rsandbox is installed
   if (!FilePath(impls::local::api::kSandboxPath).exists())
   {
      LOG_ERROR_MESSAGE("Sandbox executable not found at: " + impls::local::api::kSandboxPath +
                        " - it must be installed to use the local spawner");
      return EXIT_FAILURE;
   }

   boost::shared_ptr<impls::FrameworkCommunicator> comms = impls::frameworkCommunicator();

   // register signal handlers
   boost::asio::signal_set signalSet(comms->ioService());
   signalSet.add(SIGINT);
   signalSet.add(SIGHUP);
   signalSet.add(SIGTERM);
   signalSet.async_wait(boost::bind(&onSignal, _2));

   // register request handlers
   comms->registerRequestHandler((plugins::ClusterInfoRequestHandler)&impls::local::api::getClusterInfo);
   comms->registerRequestHandler((plugins::SubmitJobRequestHandler)&impls::local::api::submitJob);
   comms->registerRequestHandler((plugins::JobStateRequestHandler)&impls::local::api::getJobState);
   comms->registerRequestHandler((plugins::JobStatusRequestHandler)&impls::local::api::getJobStatus);
   comms->registerRequestHandler((plugins::JobControlRequestHandler)&impls::local::api::controlJob);
   comms->registerRequestHandler((plugins::JobOutputRequestHandler)&impls::local::api::getJobOutput);
   comms->registerRequestHandler((plugins::JobResourceUtilizationRequestHandler)
                                 &impls::local::api::getJobResourceUtilization);

   // initialize process supervisor
   impls::process_supervisor::init(comms->ioService());

   // start communication with Job Spawner framework
   Error error = comms->start();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // wait for exit signal
   boost::unique_lock<boost::mutex> lock(s_mutex);
   if (!s_exit)
      s_cond.wait(lock);

   // stop communicator before exiting process
   LOG_INFO_MESSAGE("Stopping plugin...");
   if (s_communicator)
      s_communicator->stop();

   // kill all child processes, but don't bother waiting for them to exit
   boost::shared_ptr<AsioProcessSupervisor> supervisor = impls::process_supervisor::get();
   supervisor->terminateAll();

   return EXIT_SUCCESS;
}
