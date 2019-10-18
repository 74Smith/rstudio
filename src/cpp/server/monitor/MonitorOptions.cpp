/*
 * MonitorOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "MonitorOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <shared_core/SafeConvert.hpp>
#include <shared_core/FilePath.hpp>

#include <core/system/Environment.hpp>

#include <monitor/MonitorConstants.hpp>
#include <monitor/audit/AuditConstants.hpp>

#include "MonitorConstants.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace monitor {

Options& options()
{
   static Options instance ;
   return instance ;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;
   
   // get the shared secret
   sharedSecret_ = core::system::getenv(kMonitorSharedSecretEnvVar);
   core::system::unsetenv(kMonitorSharedSecretEnvVar);

   // monitor options
   std::string auditRConsoleFormat, auditRSessionsFormat;
   int graphitePort;
   options_description monitor("monitor");
   monitor.add_options()
     (kMonitorDomainSocket,
      value<std::string>(&domainSocket_)
                           ->default_value("/var/run/rstudio-server/rstudio-rserver/rserver-monitor.socket"),
     "path for unix domain socket to listen on")
     (kMonitorDataPath,
      value<std::string>(&monitorDataPath_)
                   ->default_value(kMonitorDefaultDataPath),
      "path to write log entries and rrd database files to")
     (kAuditDataPath,
      value<std::string>(&auditDataPath_)
                    ->default_value(kAuditDefaultDataPath),
      "path to write audit data to")
     (kMonitorCreateDataDirs,
      value<bool>(&createDataDirs_)->default_value(false),
      "automatically create data directories")
     (kMonitorRStudioSessionMetrics,
      value<bool>(&rstudioSessionMetrics_)->default_value(false),
      "collect metrics on running rstudio sessions")
     (kMonitorStderrEnabled,
     value<bool>(&stderrEnabled_)->default_value(false),
     "enable logging of metrics to stderr")
     (kMonitorRrdEnabled,
     value<bool>(&rrdEnabled_)->default_value(true),
     "enable logging of metrics to rrd")
     (kMonitorRrdRrdtoolBinary,
      value<std::string>(&rrdRrdtoolBinary_)->default_value(
                                             kMonitorDefaultRrdBinaryPath),
      "path to rrdtool binary")
     (kMonitorGraphiteEnabled,
     value<bool>(&graphiteEnabled_)->default_value(false),
     "enable logging of metrics to graphite")
     (kMonitorGraphiteHost,
     value<std::string>(&graphiteHost_)->default_value("127.0.0.1"),
     "host to send graphite metrics to")
     (kMonitorGraphitePort,
     value<int>(&graphitePort)->default_value(kMonitorDefaultGraphitePort),
     "port to send graphite metrics to")
     (kMonitorGraphiteClientId,
     value<std::string>(&graphiteClientId_)->default_value(""),
     "optional client id to include along with graphite metrics")
     (kMonitorIntervalSeconds,
     value<int>(&intervalSeconds_)->default_value(60),
     "frequency of metric collection in seconds")
     (kAuditRConsole,
     value<std::string>(&auditRConsole_)->default_value(kAuditRConsoleNone),
     "enable auditing of commands entered at the R console")
     (kAuditRConsoleUserLimitMonths,
      value<int>(&auditRConsoleUserLimitMonths_)
                   ->default_value(kAuditRConsoleUserLimitMonthsDefault),
      "number of months of user console data to retain in the audit directory")
     (kAuditRConsoleUserLimitMb,
     value<int>(&auditRConsoleUserLimitMb_)
                    ->default_value(kAuditRConsoleUserLimitMbDefault),
     "mb limit on user console actions to retain in the audit log")
     (kAuditRConsoleCompress,
     value<bool>(&auditRConsoleCompress_)->default_value(true),
     "compress console audit log using gzip (gz) compression")
     (kAuditRConsoleFormat,
     value<std::string>(&auditRConsoleFormat)->default_value(kAuditFormatCsv),
     "format for console audit log (csv or json)")
     (kAuditRSessions,
     value<bool>(&auditRSessions_)->default_value(false),
     "enable auditing of session actions")
     (kAuditRSessionsLimitMonths,
      value<int>(&auditRSessionsLimitMonths_)
                  ->default_value(kAuditRSessionsLimitMonthsDefault),
      "number of months of session action data to retain in the audit directory")
     (kAuditRSessionsLimitMb,
     value<int>(&auditRSessionsLimitMb_)
                  ->default_value(kAuditRSessionsLimitMbDefault),
     "mb limit on session actions to retain in the audit log")
     (kAuditRSessionsFormat,
     value<std::string>(&auditRSessionsFormat)->default_value(kAuditFormatCsv),
     "format for session audit log (csv or json)");

   // define options
   program_options::OptionsDescription optionsDesc("rserver-monitor");
   optionsDesc.commandLine.add(monitor);
   optionsDesc.configFile.add(monitor);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   // convert port to string
   graphitePort_ = safe_convert::numberToString(graphitePort,
                                                kMonitorDefaultGraphitePort);

   // convert audit formats to enum
   if (auditRConsoleFormat == kAuditFormatCsv)
      auditRConsoleRecordFormat_ = AuditRecordCsv;
   else if (auditRConsoleFormat == kAuditFormatJson)
      auditRConsoleRecordFormat_ = AuditRecordJson;
   else
      auditRConsoleRecordFormat_ = AuditRecordCsv;

   if (auditRSessionsFormat == kAuditFormatCsv)
      auditRSessionsRecordFormat_ = AuditRecordCsv;
   else if (auditRSessionsFormat == kAuditFormatJson)
      auditRSessionsRecordFormat_ = AuditRecordJson;
   else
      auditRSessionsRecordFormat_ = AuditRecordCsv;

   // return status
   return ProgramStatus::run();
}

} // namespace monitor
} // namespace rstudio
