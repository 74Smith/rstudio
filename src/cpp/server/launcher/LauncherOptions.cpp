/*
 * LauncherOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "LauncherOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/Environment.hpp>

#include <monitor/MonitorConstants.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace launcher {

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

   // launcher options
   options_description launcher("launcher");
   launcher.add_options()
      ("server-user",
       value<std::string>(&serverUser_),
       "user to run server as")
      ("pam-profile",
       value<std::string>(&pamProfile_));
   
   // define program options (allow positional specification)
   program_options::OptionsDescription optionsDesc("rserver-launcher");
   optionsDesc.commandLine.add(launcher);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;
   
   // return status
   return ProgramStatus::run();
}

} // namespace launcher
} // namespace rstudio
