/*
 * MonitorMain.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <core/CrashHandler.hpp>
#include <shared_core/Error.hpp>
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

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::monitor;
using namespace boost::placeholders;
using boost::bind;

namespace {

void createDataDir(const FilePath& dataDir)
{
   Error error = dataDir.ensureDirectory();
   if (error)
      LOG_ERROR(error);
}

void createDataDirs(const monitor::Options& options)
{
   createDataDir(options.rrdPath());
   createDataDir(options.logPath());
   createDataDir(options.eventsPath());
}

} // anonymous namespace

int main(int argc, char * const argv[]) 
{
   try
   {       
      // initialize log based on executable name
      FilePath exePath;
      Error error = core::system::executablePath(argv[0], &exePath);
      if (error)
      {
         std::cerr << error << std::endl;
         return EXIT_FAILURE;
      }

      core::log::setProgramId(exePath.getStem());

      // monitor also logs to file, so we initialize a system logger here
      core::system::initializeSystemLog(exePath.getStem(), core::log::LogLevel::WARN);

      // ignore SIGPIPE
      error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // catch unhandled exceptions
      error = core::crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      // read program options
      monitor::Options& options = monitor::options();
      core::ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode();

      // create data dirs if requested
      if (options.createDataDirs())
         createDataDirs(options);

      // backends we will pass to the monitor
      std::vector<MetricBackend> backends;

      // initialize stderr
      if (options.stderrEnabled())
      {
         backends.push_back(monitor::stderrBackend());
      }

      // initialize rrdtool
      // RRD is a license-gated feature. Gating was performed in the server to determine
      // if this option should be passed to the monitor. We don't need to check again.
      boost::scoped_ptr<rrd::RRDTool> pRRDTool;
      if (options.rrdEnabled())
      {
         // create rrd tool
         pRRDTool.reset(new rrd::RRDTool(options.rrdRrdtoolBinary(),
                                         options.rrdPath().getAbsolutePath(),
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
      // Grahite is a license-gated feature. Gating was performed in the server to determine
      // if this option should be passed to the monitor. We don't need to check again.
      boost::scoped_ptr<graphite::GraphiteService> pGraphite;
      if (options.graphiteEnabled())
      {
         // initialize graphite
         pGraphite.reset(new graphite::GraphiteService(options.graphiteHost(),
                                                       options.graphitePort(),
                                                       options.graphiteClientId()));

         // create a graphite backend
         MetricBackend graphiteBackend(
           bind(&graphite::GraphiteService::submitMetric, pGraphite.get(), _1),
           bind(&graphite::GraphiteService::submitMultiMetric,
                pGraphite.get(), _1),
           bind(&graphite::GraphiteService::poll, pGraphite.get()));
         backends.push_back(graphiteBackend);
      }

      // audit options
      // Auditing R Console and Sessions is a license-gated feature. Gating was performed in the
      // server to determine if this option should be passed to the monitor. We don't need to check again.
      AuditOptions auditOptions;
      auditOptions.auditRConsole = monitor::options().auditRConsole();
      auditOptions.auditRConsoleUserLimitMonths = monitor::options().auditRConsoleUserLimitMonths();
      auditOptions.auditRConsoleUserLimitMb = monitor::options().auditRConsoleUserLimitMb();
      auditOptions.auditRConsoleCompress = monitor::options().auditRConsoleCompress();
      auditOptions.auditRConsoleFormat = monitor::options().auditRConsoleRecordFormat();
      auditOptions.rConsolePath = monitor::options().rConsolePath();
      auditOptions.auditRSessions = monitor::options().auditRSessions();
      auditOptions.auditRSessionsLimitMonths = monitor::options().auditRSessionsLimitMonths();
      auditOptions.auditRSessionsLimitMb = monitor::options().auditRSessionsLimitMb();
      auditOptions.auditRSessionsFormat = monitor::options().auditRSessionsRecordFormat();
      auditOptions.rSessionsPath = monitor::options().rSessionsPath();

      // run the monitor
      error = monitor::run(options.domainSocket(),
                           options.sharedSecret(),
                           options.rstudioSessionMetrics(),
                           backends,
                           options.logPath(),
                           options.eventsPath(),
                           auditOptions,
                           FilePath(options.rrdRrdtoolBinary()),
                           FilePath(options.rrdPath()));
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}

