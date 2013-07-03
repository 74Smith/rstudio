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
#include <core/ProgramStatus.hpp>

#include <monitor/Monitor.hpp>

#include <monitor/rrd/RRDTool.hpp>
#include <monitor/graphite/GraphiteService.hpp>

#include "MonitorOptions.hpp"
#include "MonitorConstants.hpp"

using namespace core;
using namespace monitor;
using boost::bind;

int main(int argc, char * const argv[]) 
{
   try
   {       
      // initialize log based on executable name
      FilePath exePath;
      Error error = core::system::executablePath(argc, argv, &exePath);
      if (error)
      {
         std::cerr << error << std::endl;
         return EXIT_FAILURE;
      }
      initializeSystemLog(exePath.stem(), core::system::kLogLevelWarning);

      // ignore SIGPIPE
      error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // read program options
      monitor::Options& options = monitor::options();
      core::ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // backends we will pass to the monitor
      std::vector<MetricBackend> backends;

      // initialize stderr
      if (options.stderrEnabled())
      {
         backends.push_back(monitor::stderrBackend());
      }

      // initialize rrdtool
      boost::scoped_ptr<rrd::RRDTool> pRRDTool;
      if (options.rrdEnabled())
      {
         // create rrd tool
         pRRDTool.reset(new rrd::RRDTool(options.rrdRrdtoolBinary(),
                                         options.rrdPath().absolutePath(),
                                         kMonitorRrdStep,
                                         kMonitorRrdHeartbeat,
                                         kMonitorRrdArchiveOneMinute,
                                         kMonitorRrdArchiveFiveMinute,
                                         kMonitorRrdArchiveHourly,
                                         kMonitorRrdArchiveDaily));



         // initialize it
         Error error = pRRDTool->initialize();
         if (!error)
         {
            MetricBackend rrdBackend(
              bind(&rrd::RRDTool::submitMetric, pRRDTool.get(), _1),
              bind(&rrd::RRDTool::submitMultiMetric, pRRDTool.get(), _1),
              bind(&rrd::RRDTool::poll, pRRDTool.get()));
            backends.push_back(rrdBackend);
         }
         else
         {
            LOG_ERROR(error);
         }
      }

      // initialize graphite
      boost::scoped_ptr<graphite::GraphiteService> pGraphite;
      if (options.graphiteEnabled())
      {
         // initialize graphite
         pGraphite.reset(new graphite::GraphiteService(options.graphiteHost(),
                                                       options.graphitePort()));

         // create a graphite backend
         MetricBackend graphiteBackend(
           bind(&graphite::GraphiteService::submitMetric, pGraphite.get(), _1),
           bind(&graphite::GraphiteService::submitMultiMetric,
                pGraphite.get(), _1),
           bind(&graphite::GraphiteService::poll, pGraphite.get()));
         backends.push_back(graphiteBackend);
      }

      // run the monitor
      error = monitor::run(options.domainSocket(),
                           options.sharedSecret(),
                           backends,
                           options.logPath(),
                           options.eventsPath());
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

