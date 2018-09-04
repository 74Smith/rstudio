/*
 * SpawnerMain.cpp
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

#include <atomic>

#include <boost/asio.hpp>

#include <core/FileLogWriter.hpp>
#include <core/LogWriter.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/SafeConvert.hpp>
#include <core/SyslogLogWriter.hpp>
#include <core/system/PosixSystem.hpp>

#include <spawner/plugins/PluginManager.hpp>

#include <spawner/SpawnerConfig.hpp>
#include <spawner/SpawnerMain.hpp>
#include <spawner/SpawnerServer.hpp>
#include <spawner/Util.hpp>

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace spawner {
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
} // namespace spawner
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

   spawner::server().stop();
   spawner::plugins::pluginManager()->stop();
}

void onSignal(int signal)
{
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));
   signalShutdown();
}

void onTotalFailure()
{
   LOG_ERROR_MESSAGE("All plugins have failed");
   signalShutdown();
}

} // anyonymous namespace

int main (int argc, char * const argv[])
{  
   // initialize system log so we capture all errors including ones which occur reading the config file
   addLogWriter(boost::shared_ptr<LogWriter>(
                   new SyslogLogWriter("rstudio-spawner", core::system::kLogLevelInfo)));

   // read spawner options
   if (argc > 2)
   {
      std::cout << "Usage: rstudio-spawner [optional path to config file]" << std::endl;
      return EXIT_FAILURE;
   }
   else if (argc == 2)
   {
      // executable called with configuration path specified
      // override the default configuration
      spawner::useFileConfig(argv[1]);
   }

   spawner::Config& config = spawner::config();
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

   // initialize secure cookie
   error = http::secure_cookie::initialize();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // warn if user is not root
   if (!realUserIsRoot())
   {
      LOG_WARNING_MESSAGE("It is recommended to run the Job Spawner as root. Without root privilege, "
                          "job information for most clusters cannot be obtained except for the running user "
                          "as user impersonation is required. Privilege is always lowered "
                          "to the configuration server setting server-user and is only modified "
                          "briefly by plugin executables to impersonate unprivileged users to interact "
                          "with cluster software.");
   }
   else
   {
      // give up root privilige if requested
      std::string runAsUser = config.serverUser();
      if (!runAsUser.empty())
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
   if (config.enableDebugLogging())
   {
      addLogWriter(boost::shared_ptr<LogWriter>(
                      new FileLogWriter("rstudio-spawner",
                                        kLogLevelDebug,
                                        config.scratchPath())));

      spawner::util::enableDebugLogging(true);
   }

   // ensure that we can dump if something goes wrong
   error = core::system::enableCoreDumps();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // create and start plugin manager
   using namespace spawner::plugins;
   s_pluginManager.reset(
            new PluginManager(config.threadPoolSize(), config.clusters(),
                              config.requestTimeoutSeconds(),
                              config.bootstrapTimeoutSeconds(),
                              config.heartbeatIntervalSeconds(),
                              config.maxMessageSize(),
                              onTotalFailure));
   error = s_pluginManager->start();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // initialize http server
   error = spawner::server().init();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // run http server
   error = spawner::server().run(config.threadPoolSize());
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // register signal handlers
   boost::asio::signal_set signalSet(spawner::server().ioService());
   signalSet.add(SIGINT);
   signalSet.add(SIGHUP);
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
   spawner::server().waitUntilStopped();

   LOG_INFO_MESSAGE("Job Spawner exiting...");
   return EXIT_SUCCESS;
}
