/*
 * LauncherMain.cpp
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

#include <launcher/LauncherMain.hpp>

#include <atomic>

#include <boost/asio.hpp>

#include <core/CrashHandler.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/system/PosixSystem.hpp>

#include <shared_core/FileLogDestination.hpp>
#include <shared_core/ILogDestination.hpp>
#include <shared_core/SafeConvert.hpp>

#include <launcher/plugins/PluginManager.hpp>

#include <launcher/LauncherConfig.hpp>
#include <launcher/LauncherCommandLineOptions.hpp>
#include <launcher/LauncherServer.hpp>
#include <launcher/LauncherVersion.hpp>
#include <launcher/Util.hpp>

#include <sys/prctl.h>

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace plugins {

// normally you might want to use a locking scheme for creating a singleton
// however, this is not a problem since we are gauranteed to call this
// in a single-threaded execution context in main
static boost::shared_ptr<PluginManager> s_pluginManager;

boost::shared_ptr<PluginManager> pluginManager()
{
   return s_pluginManager;
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

namespace {

boost::mutex s_mutex;
boost::condition_variable s_cond;
bool s_stop = false;

void signalShutdown()
{
   // signal that we are ready to exit
   boost::unique_lock<boost::mutex> lock(s_mutex);
   s_stop = true;
   s_cond.notify_all();
}

void shutdown()
{
   LOG_INFO_MESSAGE("Stopping server...");

   job_launcher::server().stop();
   job_launcher::plugins::pluginManager()->stop();
}

void onSignal(int signal)
{
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));
   signalShutdown();
}

void onSighup()
{
   // forward SIGHUP signal to child plugins so that they can reload configuration
   // (if applicable)
   std::set<std::string> procs;
   for (const auto& cluster : job_launcher::config().clusters())
      procs.insert(cluster->pluginFile().getFilename());

   Error error = core::system::sendSignalToSpecifiedChildProcesses(procs, SIGHUP);
   if (error)
   {
      error.addProperty("description", "Error occurred while notifying child plugins of SIGHUP");
      LOG_ERROR(error);
   }
   else
      LOG_INFO_MESSAGE("Successfully notified children of SIGHUP");
}

void onTotalFailure()
{
   LOG_ERROR_MESSAGE("All plugins have failed");
   signalShutdown();
}

void printVersion()
{  
   std::cout << "Version " <<
                job_launcher::version::versionMajor << "." <<
                job_launcher::version::versionMinor << std::endl
             << "Plugin API Version " <<
                job_launcher::version::kPluginApiVersionMajor << "." <<
                job_launcher::version::kPluginApiVersionMinor << "." <<
                job_launcher::version::kPluginApiVersionPatch << std::endl;
}

void initLog(const std::string& programId, core::log::LogLevel logLevel)
{
   core::log::setProgramId(programId);
   initializeLog(programId, logLevel);
}

} // anyonymous namespace

int main (int argc, char * const argv[])
{  
   // initialize system log so we capture all errors including ones which occur reading the config file
   initLog("rstudio-launcher", core::log::LogLevel::INFO);

   registerSighupHandler(onSighup);

   // read command-line options
   std::ostringstream osWarnings;
   job_launcher::CommandLineOptions& options = job_launcher::options();
   ProgramStatus status = options.read(argc, argv, osWarnings);
   std::string warnings = osWarnings.str();

   if (options.checkVersion())
   {
      printVersion();
      return EXIT_SUCCESS;
   }

   if (!options.configFile().empty())
   {
      // executable called with configuration path specified
      // override the default configuration
      job_launcher::useFileConfig(options.configFile());
   }

   job_launcher::Config& config = job_launcher::config();
   Error error = config.read();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // perform more stringent config validation
   error = config.validate();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   if (status.exit())
   {
      if (!warnings.empty())
         program_options::reportWarnings(warnings, ERROR_LOCATION);

      return status.exitCode();
   }

   // initialize secure cookie
   error = http::secure_cookie::initialize(config.secureCookieKeyFile());
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // warn if user is not root
   if (!realUserIsRoot())
   {
      if (!config.unprivilegedMode())
      {
         LOG_ERROR_MESSAGE("It is recommended to run the Job Launcher as root. Without root privilege, "
                           "job information for most clusters cannot be obtained except for the running user "
                           "as user impersonation is required. Privilege is always lowered "
                           "to the configuration server setting server-user and is only modified "
                           "briefly by plugin executables to impersonate unprivileged users to interact "
                           "with cluster software. To run the launcher without root privilege, set the "
                           "unprivileged setting to true. Otherwise, re-run with root privilege.");
         return EXIT_FAILURE;
      }

      LOG_INFO_MESSAGE("Running in unprivileged single-user mode");
   }
   else
   {
      // give up root privilige if requested
      std::string runAsUser = config.serverUser();
      if (!runAsUser.empty())
      {
         // before dropping privilege, get the current value of PDEATHSIG
         // if this is set, we need to restore it after changing users
         int sig = 0;
         int res = ::prctl(PR_GET_PDEATHSIG, &sig);
         if (res != 0)
            LOG_ERROR(systemError(errno, ERROR_LOCATION));

         // drop root priv
         Error error = temporarilyDropPriv(runAsUser);
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }

         // restore PDEATHSIG (if it was set)
         if (sig > 0)
         {
            res = ::prctl(PR_SET_PDEATHSIG, sig);
            if (res != 0)
               LOG_ERROR(systemError(errno, ERROR_LOCATION));
         }
      }
   }

   // initialize debug logging if requested
   if (config.enableDebugLogging())
   {
      // file log destination might already exist (by default logging.conf, most likely)
      // log to file with a different name so we don't clobber over the regular log file
      std::string logName = "rstudio-launcher-debug";

      core::log::FileLogOptions options(config.loggingDir(), false);
      core::log::addLogDestination(
         std::shared_ptr<core::log::ILogDestination>(
            new core::log::FileLogDestination(
               core::system::generateShortenedUuid(),
               log::LogLevel::DEBUG,
               log::LogMessageFormatType::PRETTY,
               logName,
               options)));
   }

   // ensure that we can dump if something goes wrong
   error = core::system::enableCoreDumps();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // catch unhandled exceptions
   error = core::crash_handler::initialize();
   if (error)
      LOG_ERROR(error);

   // create plugin manager
   using namespace job_launcher::plugins;
   s_pluginManager.reset(
            new PluginManager(config.threadPoolSize(), config.clusters(),
                              config.requestTimeoutSeconds(),
                              config.bootstrapTimeoutSeconds(),
                              config.heartbeatIntervalSeconds(),
                              config.jobExpiryHours(),
                              config.maxMessageSize(),
                              onTotalFailure));

   // start plugin manager and begin communication with plugins
   error = s_pluginManager->start();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // initialize http server
   error = job_launcher::server().init();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // run http server
   error = job_launcher::server().run(config.threadPoolSize());
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // register signal handlers
   boost::asio::signal_set signalSet(job_launcher::server().ioService());
   signalSet.add(SIGINT);
   signalSet.add(SIGTERM);
   signalSet.async_wait(boost::bind(&onSignal, _2));

   // ignore SIGPIPE
   error = ignoreSignal(SigPipe);
   if (error)
      LOG_ERROR(error);

   // wait until we are told to exit
   boost::unique_lock<boost::mutex> lock(s_mutex);
   if (!s_stop)
   {
      s_cond.wait(lock, [&]{return s_stop;});
   }
   shutdown();

   // make sure all http threads gracefully exit
   job_launcher::server().waitUntilStopped();

   LOG_INFO_MESSAGE("Job Launcher exiting...");
   return EXIT_SUCCESS;
}
