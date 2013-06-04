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

#include <monitor/Monitor.hpp>

using namespace core;
using namespace monitor;

namespace {

using namespace metrics;

std::vector<Metric> scanForMetrics()
{
   std::vector<Metric> metrics;

   return metrics;
}

std::vector<rrd::Command> metricToRRDCommands(const Metric& metric)
{
   std::vector<rrd::Command> commands;


   return commands;
}

std::vector<graphite::Command> metricToGraphiteCommands(const Metric& metric)
{
   std::vector<graphite::Command> commands;

   return commands;
}

} // anonymous namespace


int main(int argc, char * const argv[]) 
{
   try
   { 
      using namespace boost;
      using namespace monitor::rrd;
      using namespace monitor::metrics;

      // initialize log
      initializeSystemLog("rserver-monitor", core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // configure monitor
      monitor::Configuration config;
      config.metricsSocket = "/tmp/rstudio-rserver/rserver-monitor.socket";
      config.metricsScanner = scanForMetrics;
      config.metricsScanInterval = boost::posix_time::seconds(60);
      config.metricToRRDCommands = metricToRRDCommands;
      config.graphiteServer = "127.0.0.1:2100";
      config.metricToGraphiteCommands = metricToGraphiteCommands;

      // run the monitor
      error = monitor::run(config);
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);




      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

