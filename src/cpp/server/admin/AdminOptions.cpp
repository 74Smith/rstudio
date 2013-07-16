/*
 * AdminOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/AdminOptions.hpp>

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/Environment.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "AdminConstants.hpp"

using namespace core ;

namespace admin {

Options& options()
{
   static Options instance ;
   return instance ;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;
   
   // get the shared secret
   monitorSharedSecret_ = core::system::getenv(kMonitorSharedSecretEnvVar);
   core::system::unsetenv(kMonitorSharedSecretEnvVar);

   // admin options
   options_description admin("admin");
   admin.add_options()
      (kAdminMonitorDataPath,
       value<std::string>(&monitorDataPath_),
       "path for log and rrd database files")
      (kAdminMonitorMinuteArchiveDays,
       value<int>(&monitorMinuteArchiveDays_),
      "days of minute level rrd data maintained")
      (kAdminRrdRrdToolBinary,
       value<std::string>(&rrdRrdtoolBinary_),
       "path to rrdtool binary")
      (kAdminWwwPath,
       value<std::string>(&wwwPath_),
       "path for admin www files")
      (kAdminMetricsPath,
       value<std::string>(&metricsPath_),
       "path containing metrics scripts")
      (kAdminUpstreamVersion,
       value<std::string>(&upstreamVersion_),
       "upstream version");
   
   // define program options
   program_options::OptionsDescription optionsDesc("rserver-admin");
   optionsDesc.commandLine.add(admin);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;
   
   // return status
   return ProgramStatus::run();
}

} // namespace admin
