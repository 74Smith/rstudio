/*
 * ActivationOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ActivationOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>


using namespace core ;

namespace activation {

Options& options()
{
   static Options instance ;
   return instance ;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;
   
   // define options
   program_options::OptionsDescription optionsDesc("rserver-activation");

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   // return status
   return ProgramStatus::run();
}

} // namespace activation
