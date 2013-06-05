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

#include <monitor/rrd/RRDTool.hpp>
#include <monitor/graphite/GraphiteService.hpp>

using namespace core;
using namespace monitor;
    
namespace {

using namespace metrics;

void scanProcessTableForMetrics(const MetricHandler& metricHandler)
{

}

void submitRRDCommands(const Metric& metric, rrd::RRDTool* pRRDTool)
{

}

void submitGraphiteCommands(const Metric& metric,
                            graphite::GraphiteService* pGraphite)
{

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

      // scanners and collectors we will pass to the monitor
      std::vector<MetricCollector> collectors;
      std::vector<MetricBackend> backends;

      // create process table scanner
      MetricCollector procTableCollector(scanProcessTableForMetrics,
                                         boost::posix_time::seconds(60));
      collectors.push_back(procTableCollector);

      // initialize rrdtool
      rrd::RRDTool rrdTool;
      error = rrdTool.initialize();
      if (!error)
      {
         // create an rrdtool collector
         MetricBackend rrdBackend(boost::bind(submitRRDCommands, _1, &rrdTool),
                                  boost::bind(&rrd::RRDTool::poll, &rrdTool));
         backends.push_back(rrdBackend);
      }
      else
      {
         LOG_ERROR(error);
      }

      // initialize graphite
      std::string address = "127.0.0.1";
      std::string port = "2100";
      graphite::GraphiteService graphiteService(address, port);
      error = graphiteService.initialize();
      if (!error)
      {
         // create a graphite collector
         MetricBackend graphiteBackend(
            boost::bind(submitGraphiteCommands, _1, &graphiteService),
            boost::bind(&graphite::GraphiteService::poll, &graphiteService));
         backends.push_back(graphiteBackend);
      }
      else
      {
         LOG_ERROR(error);
      }

      // run the monitor
      error = monitor::run("/tmp/rstudio-rserver/rserver-monitor.socket",
                           collectors,
                           backends);
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

