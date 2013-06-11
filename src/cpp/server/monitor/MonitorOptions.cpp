/*
 * MonitorOptions.cpp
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

#include "MonitorOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/SafeConvert.hpp>
#include <core/FilePath.hpp>

#include <core/system/Environment.hpp>

#include "MonitorConstants.hpp"

using namespace core ;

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
                           ->default_value(kMonitorDefaultSocketPath),
     "path for unix domain socket to listen on")
     (kMonitorStderrEnabled,
     value<bool>(&stderrEnabled_)->default_value(false),
     "enable logging of metrics to stderr")
     (kMonitorRrdEnabled,
     value<bool>(&rrdEnabled_)->default_value(true),
     "enable logging of metrics to rrd")
     (kMonitorRrdPath,
     value<std::string>(&rrdPath_)
                     ->default_value("/var/lib/rstudio-server/rrd"),
      "path to write rrd database files to")
     (kMonitorRrdArchiveOneMinute,
       value<int>(&rrdArchiveOneMinute_)->default_value(43200), // 30 days
       "number of minutes to archive one minute metrics")
     (kMonitorRrdArchiveFiveMinute,
         value<int>(&rrdArchiveFiveMinute_)->default_value(25920), // 90 days
         "number of minutes to archive five minute metrics")
     (kMonitorRrdArchiveHourly,
       value<int>(&rrdArchiveHourly_)->default_value(8760), // 365 days
       "number of hours to archive hourly metrics")
     (kMonitorRrdArchiveDaily,
      value<int>(&rrdArchiveDaily_)->default_value(1825), // 5 years
      "number of days to archive daily metrics")
     (kMonitorRrdRrdtoolBinary,
      value<std::string>(&rrdRrdtoolBinary_)->default_value("rrdtool"),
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
   
   // return status
   return ProgramStatus::run();
}

} // namespace monitor
