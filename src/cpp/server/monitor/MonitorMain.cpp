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
#include <core/DateTime.hpp>

#include <core/system/System.hpp>
#include <core/system/Process.hpp>
#include <core/ProgramStatus.hpp>

#include <monitor/Monitor.hpp>

#include <monitor/rrd/RRDTool.hpp>
#include <monitor/graphite/GraphiteService.hpp>

#include <boost/asio/ip/host_name.hpp>
#include <server/ServerConstants.hpp>

#include "MonitorOptions.hpp"

using namespace core;
using namespace monitor;
using boost::bind;
    
namespace {

using namespace metrics;


void scanProcessTableForMetrics(const MetricHandler& metricHandler)
{

}

void submitRRDCommands(const Metric& metric, rrd::RRDTool* pRRDTool)
{

}

void submitGraphiteCommands(const Metric& metric,
                            graphite::graphite_ptr pGraphite)
{
   // format: <hostname>.<scope>.<name>
   std::string hostname = boost::asio::ip::host_name();
   std::stringstream ss;
   ss << hostname << "." << metric.scope() << "." << metric.name();

   // create graphite command
   graphite::Command command(ss.str(), metric.value(), metric.timestamp());

   // submit command to graphite service
   pGraphite->submitCommand(command);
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

      // read program options
      monitor::Options& options = monitor::options();
      core::ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // scanners and collectors we will pass to the monitor
      std::vector<MetricCollector> collectors;
      std::vector<MetricBackend> backends;

      // create process table scanner
      MetricCollector procTableCollector(
                 scanProcessTableForMetrics,
                 boost::posix_time::seconds(options.intervalSeconds()));
      collectors.push_back(procTableCollector);

      // initialize stderr
      if (options.stderrEnabled())
      {
         backends.push_back(monitor::stderrBackend());
      }

      // initialize rrdtool
      rrd::RRDTool rrdTool(options.rrdPath());
      if (options.rrdEnabled())
      {
         Error error = rrdTool.initialize();
         if (!error)
         {
            MetricBackend rrdBackend(bind(submitRRDCommands, _1, &rrdTool),
                                     bind(&rrd::RRDTool::poll, &rrdTool));
            backends.push_back(rrdBackend);
         }
         else
         {
            LOG_ERROR(error);
         }
      }

      // initialize graphite
      graphite::graphite_ptr graphite(
           new graphite::GraphiteService(options.graphiteHost(),
                                         options.graphitePort()));

      if (options.graphiteEnabled())
      {
         Error error = graphite->initialize();
         if (!error)
         {
            // create a graphite collector
            MetricBackend graphiteBackend(
                   bind(&submitGraphiteCommands, _1, graphite),
                   bind(&graphite::GraphiteService::poll, graphite));
            backends.push_back(graphiteBackend);
         }
         else
         {
            LOG_ERROR(error);
         }
      }

      // run the monitor
      error = monitor::run(kMonitorSocketPath,
                           options.sharedSecret(),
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

