/*
 * SandboxOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "SandboxOptions.hpp"

#include <boost/algorithm/string/predicate.hpp>

#include <core/FilePath.hpp>
#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>

using namespace core ;

namespace sandbox {

Options& options()
{
   static Options instance ;
   return instance ;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;
   
   // sandbox options
   std::string sandboxHome, sandboxTemp;
   options_description sandbox("sandbox");
   sandbox.add_options()
         ("username,U",
          value<std::string>(&username_),
          "switch to username in sandbox")
         ("homedir,H",
          value<std::string>(&sandboxHome),
          "sandbox home directory")
         ("tempdir,T",
          value<std::string>(&sandboxTemp),
          "sandbox temp directory")
         ("command",
          value<std::vector<std::string> >(),
          "Command and arguments");

   // define program options (allow arbitrary positional args at the end)
   program_options::OptionsDescription optionsDesc("rsandbox");
   optionsDesc.commandLine.add(sandbox);
   optionsDesc.positionalOptions.add("command", -1);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc,
                                                      argc,
                                                      argv,
                                                      &commandArgs_);
   if (status.exit())
      return status;

   // verify that sandbox home exists
   sandboxHome_ = FilePath(sandboxHome);
   if (!sandboxHome_.exists())
   {
      std::string errMsg = "Sandbox home " + sandboxHome + " doesn't exist";
      program_options::reportError(errMsg, ERROR_LOCATION);
      return ProgramStatus::exitFailure();
   }

   // verify that it's within /home (this means that it will be
   // "mounted over" so that peer sandbox processes can't see
   // eachother's sandbox home directories)
   if (!boost::algorithm::starts_with(sandboxHome, "/home/"))
   {
      std::string errMsg = "Sandbox home must be within /home";
      program_options::reportError(errMsg, ERROR_LOCATION);
      return ProgramStatus::exitFailure();
   }

   // verify that sandbox temp exists
   sandboxTemp_ = FilePath(sandboxTemp);
   if (!sandboxTemp_.exists())
   {
      std::string errMsg = "Sandbox temp " + sandboxTemp + " doesn't exist";
      program_options::reportError(errMsg, ERROR_LOCATION);
      return ProgramStatus::exitFailure();
   }

   // verify that it's within /tmp (this means that it will be
   // "mounted over" so that peer sandbox processes can't see
   // eachother's sandbox temp directories)
   if (!boost::algorithm::starts_with(sandboxTemp, "/tmp/"))
   {
      std::string errMsg = "Sandbox temp must be within /tmp";
      program_options::reportError(errMsg, ERROR_LOCATION);
      return ProgramStatus::exitFailure();
   }

   // verify we have at least one command
   if (commandArgs_.empty())
   {
      std::string errMsg = "No command specified for sandbox";
      program_options::reportError(errMsg, ERROR_LOCATION);
      return ProgramStatus::exitFailure();
   }

   // extract command
   command_ = *commandArgs_.begin();

   // verify the command uses an absolute path
   if (!boost::algorithm::starts_with(command_, "/"))
   {
      std::string errMsg = "Command '" + command_ + "' is not an absolute path";
      program_options::reportError(errMsg, ERROR_LOCATION);
      return ProgramStatus::exitFailure();
   }

   // verify the command exists
   if (!FilePath::exists(command_))
   {
      std::string errMsg = "Command '" + command_ + "' does not exist";
      program_options::reportError(errMsg, ERROR_LOCATION);
      return ProgramStatus::exitFailure();
   }

   // return success
   return ProgramStatus::run();
}

} // namespace sandbox
