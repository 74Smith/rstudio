/*
* MainUtils.cpp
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

#include "impls/MainUtils.hpp"

#include <boost/asio.hpp>

#include <core/ProgramOptions.hpp>
#include <core/FileLogWriter.hpp>
#include <core/LogWriter.hpp>
#include <core/ProgramStatus.hpp>
#include <core/SafeConvert.hpp>
#include <core/SyslogLogWriter.hpp>
#include <core/system/PosixSystem.hpp>

#include <launcher/Util.hpp>

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace main_utils {

namespace {

bool s_exit = false;
boost::mutex s_mutex;
boost::condition_variable s_cond;

void signalShutdown() {
   // signal that we are ready to exit
   boost::unique_lock<boost::mutex> lock(s_mutex);
   s_exit = true;
   s_cond.notify_all();
}

void onSignal(int signal) {
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));
   signalShutdown();
}

void onFrameworkError(const Error &error) {
   LOG_ERROR(error);
   LOG_ERROR_MESSAGE("Received fatal error while attempting to communicate with Job Launcher Framework.");

   signalShutdown();
}

} // anonymous namespace

int initialize(
   int argc,
   char** argv,
   const std::string& pluginName,
   OptionsBase* options,
   boost::shared_ptr<impls::FrameworkCommunicator>& comms)
{
   addLogWriter(boost::shared_ptr<LogWriter>(new SyslogLogWriter(pluginName, kLogLevelInfo)));

   std::ostringstream osWarnings;
   ProgramStatus status = options->read(argc, argv, osWarnings) ;
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status.exitCode();

   // initialize debug logging if requested
   if (options->enableDebugLogging())
   {
      addLogWriter(boost::shared_ptr<LogWriter>(
         new FileLogWriter(pluginName,
                           kLogLevelDebug,
                           options->scratchPath())));
      util::enableDebugLogging(true);
   }

   comms.reset(new impls::FrameworkCommunicator(
      options->heartbeatIntervalSeconds(),
      options->threadPoolSize(),
      onFrameworkError));

   // register signal handlers
   boost::asio::signal_set signalSet(comms->ioService());
   signalSet.add(SIGINT);
   signalSet.add(SIGHUP);
   signalSet.add(SIGTERM);
   signalSet.async_wait(boost::bind(&onSignal, _2));

   // ignore SIGPIPE
   Error error = ignoreSignal(SigPipe);
   if (error)
      LOG_ERROR(error);

   // ensure that we can dump if something goes wrong
   error = rstudio::core::system::enableCoreDumps();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   return EXIT_SUCCESS;
}

// Does the following (in order):
//    1. Initializes the API
//    2. Starts the framework communicator
//    3. runs until shutdown is requested
//    4. stops the framework communicator
int run(
   boost::shared_ptr<impls::ApiBase> api,
   boost::shared_ptr<impls::FrameworkCommunicator> comms)
{
   Error error = api->init();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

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

   return EXIT_SUCCESS;
}

} // namespace main_utils
} // namespace impls
} // namespace job_launcher
} // namespace rstudio