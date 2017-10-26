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

#include <core/FileLogWriter.hpp>
#include <core/LogWriter.hpp>
#include <core/SyslogLogWriter.hpp>
#include <core/system/PosixSystem.hpp>

#include "Options.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::spawner;

int main(int argc, char** argv)
{
   // initialize system log so we capture all errors including ones which occur reading the config file
   addLogWriter(boost::shared_ptr<LogWriter>(
                   new SyslogLogWriter("rstudio-local-spawner", kLogLevelWarning)));

   // read program options
   impls::local::Options& options = impls::local::options();
   std::ostringstream osWarnings;
   ProgramStatus status = options.read(argc, argv, osWarnings) ;
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status.exitCode() ;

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
   }

   return EXIT_SUCCESS;
}
