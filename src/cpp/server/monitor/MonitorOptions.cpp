/*
 * MonitorOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "MonitorOptions.hpp"

#include <boost/asio/ip/host_name.hpp>

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/SafeConvert.hpp>
#include <core/FilePath.hpp>

#include <core/system/Environment.hpp>

#include <monitor/MonitorConstants.hpp>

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
   int graphitePort;
   options_description monitor("monitor");
   monitor.add_options()
     (kMonitorDomainSocket,
      value<std::string>(&domainSocket_)
                           ->default_value(kMonitorSocketPath),
     "path for unix domain socket to listen on")
     (kMonitorDataPath,
      value<std::string>(&dataPath_)
                   ->default_value(kMonitorDefaultDataPath),
      "path to write log entries and rrd database files to")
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
     "client id to include along with metrics (defaults to hostname)")
     (kMonitorIntervalSeconds,
     value<int>(&intervalSeconds_)->default_value(60),
     "frequency of metric collection in seconds");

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

   // provide a default client id if none was specified
   if (graphiteClientId_.empty())
      graphiteClientId_ = boost::asio::ip::host_name();
   
   // return status
   return ProgramStatus::run();
}

} // namespace monitor
} // namespace rstudio
