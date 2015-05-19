/*
 * WorkspacesMain.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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


#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/System.hpp>

#include <core/r_util/REnvironment.hpp>

#include <monitor/MonitorClient.hpp>

#include "WorkspacesOptions.hpp"

using namespace rstudio;
using namespace rstudio::core;
using namespace session::workspaces ;


int main(int argc, char * const argv[]) 
{
   try
   {
      // initialize log
      initializeSystemLog("rworkspaces" + core::system::username(),
                          core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // ensure LANG
      r_util::ensureLang();

      // read program options 
      Options& options = session::workspaces::options();
      ProgramStatus status = options.read(argc, argv); 
      if ( status.exit() )
         return status.exitCode();


      // initialize monitor and register monitor log writer
      monitor::initializeMonitorClient(kMonitorSocketPath,
                                       options.monitorSharedSecret());
      core::system::addLogWriter(monitor::client().createLogWriter(
                                             options.programIdentity()));



      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

