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

#include <server/ServerConstants.hpp>

using namespace core ;

namespace monitor {

namespace {

const int kDefaultGraphitePort = 2003;

} // anonymous namespace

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
     ("stderr-enabled",
     value<bool>(&stderrEnabled_)->default_value(false),
     "enable logging of metrics to stderr")
     ("rrd-enabled",
     value<bool>(&rrdEnabled_)->default_value(true),
     "enable logging of metrics to rrd")
     ("graphite-enabled",
     value<bool>(&graphiteEnabled_)->default_value(false),
     "enable logging of metrics to graphite")
     ("graphite-host",
     value<std::string>(&graphiteHost_)->default_value("127.0.0.1"),
     "host to send graphite metrics to")
     ("graphite-port",
     value<int>(&graphitePort)->default_value(kDefaultGraphitePort),
     "port to send graphite metrics to")
     ("collect-frequency-seconds",
     value<int>(&collectFrequencySeconds_)->default_value(60),
     "frequently of metric collection in seconds");

   // define options (allow positional specification)
   FilePath defaultConfigPath("/etc/rstudio/monitor.conf");
   std::string configFile = defaultConfigPath.exists() ?
                                 defaultConfigPath.absolutePath() : "";
   program_options::OptionsDescription optionsDesc("rserver-monitor",
                                                   configFile);
   optionsDesc.commandLine.add(monitor);
   optionsDesc.configFile.add(monitor);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   // convert port to string
   graphitePort_ = safe_convert::numberToString(graphitePort,
                                                kDefaultGraphitePort);
   
   // return status
   return ProgramStatus::run();
}

} // namespace monitor
