/*
 * SupervisorMain.cpp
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


#include <iostream>
#include <stdio.h>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/System.hpp>
#include <core/system/PosixChildProcessTracker.hpp>

#include <core/r_util/RSessionLaunchProfile.hpp>

#include "EventService.hpp"
#include "SupervisorOptions.hpp"

using namespace core;
using namespace supervisor;

namespace {

// use a child process tracker for reaping sessions
core::system::ChildProcessTracker& childProcessTracker()
{
   static core::system::ChildProcessTracker instance;
   return instance;
}

void handleStdInput(const std::string& input)
{
   // parse to json object
   json::Value inputJsonValue;
   if (!json::parse(input, &inputJsonValue))
   {
      LOG_ERROR_MESSAGE("Unable to parse input: " + input);
      return;
   }
   if (inputJsonValue.type() != json::ObjectType)
   {
      LOG_ERROR_MESSAGE("Input json was not a json object: " + input);
      return;
   }

   // convert json to launch profile
   json::Object inputJson = inputJsonValue.get_obj();
   r_util::SessionLaunchProfile profile =
                     r_util::sessionLaunchProfileFromJson(inputJson);


   // launch the process
   PidType pid = -1;
   Error error = core::system::launchChildProcess(profile.executablePath,
                                                  profile.runAsUser,
                                                  profile.config,
                                                  &pid);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // track the pid
   childProcessTracker().addProcess(pid);
}

void handleSigChild()
{
   childProcessTracker().notifySIGCHILD();
}

} // anonymous namespace


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      initializeSystemLog("rserver-supervisor", core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // read options
      Options& options = supervisor::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // drop priv if requested
      if (core::system::realUserIsRoot() && !options.runAsUser().empty())
      {
         std::string runAsUser(argv[1]);
         Error error = core::system::temporarilyDropPriv(options.runAsUser());
         if (error)
            return core::system::exitFailure(error, ERROR_LOCATION);
      }

      // run event service
      supervisor::EventService eventService(handleStdInput, handleSigChild);
      error = eventService.run();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

