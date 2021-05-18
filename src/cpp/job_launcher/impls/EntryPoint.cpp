/*
* EntryPoint.cpp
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

#include <impls/EntryPoint.hpp>

#include <boost/asio.hpp>

#include <core/CrashHandler.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/PosixSystem.hpp>

#include <shared_core/FileLogDestination.hpp>
#include <shared_core/ILogDestination.hpp>
#include <shared_core/SafeConvert.hpp>
#include <shared_core/StderrLogDestination.hpp>

#include <launcher/ConfigConstants.hpp>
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
std::string s_stderrLogId;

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
   log::setProgramId(pluginName);
   initializeLog(pluginName, log::LogLevel::INFO);

   std::shared_ptr<log::ILogDestination> stderrLogDestination = log::getStderrLogDestination();
   if (!stderrLogDestination)
   {
      // turn on stderr logging while we handle options parsing
      // this ensures that any configuration-related error information
      // is delivered to the job launcher service so the user can see it
      // afterwards, we will disable it to continue logging to syslog
      //
      // note we only do this if stderr wasn't already configured to be logged to
      // otherwise we would log all plugin messages twice during startup
      std::shared_ptr<log::ILogDestination> stderrLogDest(new log::StderrLogDestination(
                                                             core::system::generateShortenedUuid(),
                                                             log::LogLevel::INFO,
                                                             log::LogMessageFormatType::PRETTY));
      log::addLogDestination(stderrLogDest);
      s_stderrLogId = stderrLogDest->getId();
   }

   std::ostringstream osWarnings;
   ProgramStatus status = options->read(argc, argv, osWarnings);
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status;

   // ensure that we have at least two threads to work with - many processes
   // in the Launcher will not work without at least two threads!
   if (options->threadPoolSize() < 2)
   {
      LOG_ERROR_MESSAGE(kConfigThreadPoolSize " must be set to at least 2. "
                           "It is recommended to use the default setting.");
      return ProgramStatus(true, boost::system::errc::invalid_argument);
   }

   // ensure scratch path exists
   if (!options->scratchPath().exists())
   {
      error = options->scratchPath().ensureDirectory();
      if (error)
      {
         LOG_ERROR_MESSAGE("Invalid scratch path " + options->scratchPath().getAbsolutePath() +
                           " - please ensure that it exists");
         return ProgramStatus(true, boost::system::errc::no_such_file_or_directory);
      }
   }
   else
   {
      // scratch path already exists - we need to make sure that the server user
      // is the owner of the directory
      if (realUserIsRoot())
      {
         error = restoreRoot();
         if (error)
         {
            error.addProperty("description", "Could not restore root privilege");
            LOG_ERROR(error);

            return ProgramStatus(true, error.getCode());
         }

         system::User serverUser;
         error = system::User::getUserFromIdentifier(options->serverUser(), serverUser);
         if (error)
         {
            error.addProperty("description",
                              "Could not retrieve server user details. Please ensure that the server user \"" +
                                 options->serverUser() + "\" exists");
            LOG_ERROR(error);

            return ProgramStatus(true, error.getCode());
         }

         error = options->scratchPath().changeOwnership(serverUser);
         if (error)
         {
            LOG_WARNING_MESSAGE("Could not change ownership of scratch path " +
                                options->scratchPath().getAbsolutePath() + " to server user " +
                                options->serverUser());
         }

         error = temporarilyDropPriv(options->serverUser());
         if (error)
         {
            error.addProperty("description", "Could not lower privilege");
            LOG_ERROR(error);

            return ProgramStatus(true, error.getCode());
         }
      }
   }

   // set scratch path default permissions to rwxr-xr-x to allow everyone to read/traverse
   // but give full access to the server user
   error = options->scratchPath().changeFileMode(core::FileMode::USER_READ_WRITE_EXECUTE_ALL_READ_EXECUTE);
   if (error)
   {
      LOG_WARNING_MESSAGE("Could not set permissions on scratch path (" +
                          options->scratchPath().getAbsolutePath() +
                          ")- it is recommended to set them to rwxr-xr-x");
   }

   // initialize debug logging if requested
   if (options->enableDebugLogging())
   {
      // file log destination might already exist (by default logging.conf, most likely)
      // log to file with a different name so we don't clobber over the regular log file
      std::string logName = pluginName + "-debug";

      core::log::FileLogOptions opts(options->loggingDir(), false);
      log::addLogDestination(std::shared_ptr<log::ILogDestination>(
         new log::FileLogDestination(core::system::generateShortenedUuid(),
                                     log::LogLevel::DEBUG,
                                     log::LogMessageFormatType::PRETTY,
                                     logName,
                                     opts)));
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

   // initialize / "bootstrap" the API
   error = api->init();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // start communication with Job Launcher framework
   error = comms->start();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // now that plugin initialization is complete,
   // disable stderr logging and just log to the configured logger(s)
   if (!s_stderrLogId.empty())
      log::removeLogDestination(s_stderrLogId);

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
