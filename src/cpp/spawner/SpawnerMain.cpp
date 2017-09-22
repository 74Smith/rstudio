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

#include <core/FileLogWriter.hpp>
#include <core/LogWriter.hpp>
#include <core/http/SecureCookie.hpp>
#include <core/SyslogLogWriter.hpp>
#include <core/system/PosixSystem.hpp>

#include <spawner/SpawnerConfig.hpp>
#include <spawner/SpawnerMain.hpp>
#include <spawner/SpawnerServer.hpp>

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace spawner {

} // namespace spawner
} // namespace rstudio

int main (int argc, char * const argv[])
{  
   // initialize system log so we capture all errors including ones which occur reading the config file
   core::system::addLogWriter(boost::shared_ptr<LogWriter>(
                                 new SyslogLogWriter("rstudio-spawner", core::system::kLogLevelWarning)));

   // read program options
   spawner::Config& config = spawner::config();
   Error error = config.read();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // initialize secure cookie
   error = core::http::secure_cookie::initialize();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // warn if user is not root
   if (!core::system::realUserIsRoot())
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
      if (runAsUser != "root")
      {
         // drop root priv
         Error error = core::system::temporarilyDropPriv(runAsUser);
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
   }

   // perform more stringent config validation
   error = config.validate();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // initialize debug logging if requested
   if (config.enableDebugLogging())
   {
      core::system::addLogWriter(boost::shared_ptr<LogWriter>(
                                    new FileLogWriter("rstudio-spawner",
                                                      core::system::kLogLevelDebug,
                                                      config.scratchPath())));
   }

   // initialize http server
   error = spawner::server().init();
   if (error)
      return core::system::exitFailure(error, ERROR_LOCATION);

   // run http server
   error = spawner::server().run(config.wwwThreadPoolSize());
   if (error)
      return core::system::exitFailure(error, ERROR_LOCATION);

   // wait until we are told to exit
   spawner::server().waitUntilStopped();

   LOG_INFO_MESSAGE("Job Spawner exiting...");
   return EXIT_SUCCESS;
}
