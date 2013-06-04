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

#include <monitor/metrics/MetricStream.hpp>

#include <monitor/http/Server.hpp>

using namespace core;

int main(int argc, char * const argv[]) 
{
   try
   { 
      using namespace boost;
      using namespace monitor;
      using namespace monitor::rrd;
      using namespace monitor::metrics;

      // initialize log
      initializeSystemLog("rserver-monitor", core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // create a metrics stream
      MetricStream metricStream;

      // create a metrics server so other processes can send us metrics
      // (hook it up directly to the metric stream)
      FilePath streamPath("/tmp/rstudio-rserver/rserver-monitor.socket");
      monitor::http::Server server(
                               "RStudio Server Monitor",
                               streamPath,
                               bind(&MetricStream::insert, &metricStream, _1));


      // do some direct scanning of the proc table in this process
      // and pump the results into the metric stream



      // start rrdtool, register it as a metrics handler, and arrange for
      // it to be called periodically to poll the rrdtool child process
      RRDTool rrdTool;
      error = rrdTool.initialize();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      metricStream.connect(bind(&RRDTool::submitMetric, &rrdTool, _1));

      server.addPeriodicWork(bind(&RRDTool::poll, &rrdTool),
                             posix_time::milliseconds(250));


      // initialize graphite, register it as a metrics handler, and arrange for
      // it to be called periodically to process network io







      // run the server
      error = server.run();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

