/*
 * MonitorMain.cpp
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
#include <core/Thread.hpp>

#include <core/system/System.hpp>
#include <core/system/Process.hpp>

#include <monitor/rrd/RRDTool.hpp>

using namespace core;
using namespace monitor;

namespace {

void onCommandResponse(const rrd::CommandResponse& response)
{
   if (response)
   {
      std::cout
            << "CMD: " << response.command.name
            << ", USER: " << response.userTime.total_milliseconds() << "ms"
            << ", SYST: " << response.systemTime.total_milliseconds() << "ms"
            << std::endl;

   }
   else
   {
      std::cerr << "ERROR: " << response.error << std::endl;
   }
}


} // anonymous namespace


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      initializeSystemLog("rserver-monitor", core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // create process supervisor
      core::system::ProcessSupervisor supervisor;

      // start rrdtool
      rrd::RRDTool rrdTool;
      error = rrdTool.initialize(&supervisor);
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // submit some test commands
      rrdTool.submitCommand(rrd::Command("cd", "/tmp"), onCommandResponse);

      // run the supervisor
      while (true)
      {
         supervisor.poll();
         boost::this_thread::sleep(boost::posix_time::milliseconds(100));
      }

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

