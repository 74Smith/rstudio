/*
* EntryPoint.cpp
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

#include <impls/EntryPoint.hpp>

#include <boost/asio.hpp>

#include <core/CrashHandler.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/PosixSystem.hpp>

#include <shared_core/FileLogDestination.hpp>
#include <shared_core/ILogDestination.hpp>
#include <shared_core/SafeConvert.hpp>
#include <shared_core/StderrLogDestination.hpp>

#include <launcher/Util.hpp>

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace entry_point {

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

void onFrameworkError(const Error &error)
{
   LOG_ERROR(error);
   LOG_ERROR_MESSAGE("Received fatal error while attempting to communicate with Job Launcher Framework.");

   signalShutdown();
}

} // anonymous namespace

ProgramStatus initialize(
   int argc,
   char** argv,
   const std::string& pluginName,
   OptionsBase* options,
   boost::shared_ptr<impls::FrameworkCommunicator>& comms)
{
   // catch unhandled exceptions
   Error error = crash_handler::initialize();
   if (error)
      LOG_ERROR(error);

   // initialize system log so we capture all errors including ones which occur reading the config file
   log::setLogLevel(log::LogLevel::INFO);
   log::setProgramId(pluginName);
   initializeSystemLog(pluginName, log::LogLevel::INFO);

   // turn on stderr logging while we handle options parsing
   // this ensures that any configuration-related error information
   // is delivered to the job launcher service so the user can see it
   // afterwards, we will disable it to continue logging to syslog
   std::shared_ptr<log::ILogDestination> stderrLogDest(new log::StderrLogDestination());
   log::addLogDestination(stderrLogDest);

   std::ostringstream osWarnings;
   ProgramStatus status = options->read(argc, argv, osWarnings) ;
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status;

   // disable stderr logging and just log to syslog now
   log::removeLogDestination(stderrLogDest->getId());

   // initialize debug logging if requested
   if (options->enableDebugLogging())
   {
      // Only one file log per plugin, ID can't be 0 or 1 since those are used for stderr and syslog.
      log::setLogLevel(log::LogLevel::DEBUG);
      log::addLogDestination(std::shared_ptr<log::ILogDestination>(
         new log::FileLogDestination(3, pluginName, options->scratchPath())));
   }

   comms.reset(new impls::FrameworkCommunicator(
      options->heartbeatIntervalSeconds(),
      options->threadPoolSize(),
      onFrameworkError));

   return status;
}

int run(
   boost::shared_ptr<impls::ApiBase> api,
   boost::shared_ptr<impls::FrameworkCommunicator> comms)
{
   // ignore SIGPIPE
   Error error = ignoreSignal(SigPipe);
   if (error)
      LOG_ERROR(error);

   // register signal handlers
   boost::asio::signal_set signalSet(comms->ioService());
   signalSet.add(SIGINT);
   signalSet.add(SIGTERM);
   signalSet.async_wait(boost::bind(&onSignal, _2));

   // ensure that we can dump if something goes wrong
   error = rstudio::core::system::enableCoreDumps();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   error = api->init();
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

} // namespace entry_point
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
