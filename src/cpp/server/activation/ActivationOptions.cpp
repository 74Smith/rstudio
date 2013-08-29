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

   options_description activation("activation") ;
   activation.add_options()
      ("user-only",
       bool_switch(&userOnly_)->default_value(false),
       "apply licensing to context of current user only")
      ("quiet",
       bool_switch(&quiet_)->default_value(false),
       "don't print status messages")
      ("proxy",
       value<std::string>(&proxy_)->default_value(""),
       "proxy server for internet requests")
      ("command",
       value<std::string>(&command_),
       "licensing command")
      ("argument",
       value<std::string>(&argument_)->default_value(""),
       "licensing command argument");

   optionsDesc.commandLine.add(activation);
   optionsDesc.positionalOptions.add("command", 1);
   optionsDesc.positionalOptions.add("argument", 1);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   // return status
   return ProgramStatus::run();
}

} // namespace activation
