/*
 * PAMSessionOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "PAMSessionOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/Environment.hpp>


using namespace rstudio::core ;

namespace rstudio {
namespace pam_session {

Options& options()
{
   static Options instance ;
   return instance ;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;
   
   // context options
   options_description context("context");
   context.add_options()
      ("server-user",
       value<std::string>(&serverUser_),
       "user to run server as")
      ("pam-profile",
       value<std::string>(&pamProfile_));
   
   // define program options (allow positional specification)
   program_options::OptionsDescription optionsDesc("pam-session");
   optionsDesc.commandLine.add(context);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;
   
   // return status
   return ProgramStatus::run();
}

} // namespace pam_session
} // namespace rstudio
