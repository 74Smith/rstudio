/*
 * SandboxOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "SandboxOptions.hpp"

#include <boost/foreach.hpp>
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
   std::vector<std::string> mounts;
   options_description sandbox("sandbox");
   sandbox.add_options()
         ("username,U",
          value<std::string>(&username_),
          "switch to username in sandbox")
         ("mount,M",
          value<std::vector<std::string> >(&mounts)
                     ->default_value(std::vector<std::string>(), "")
                     ->composing(),
          "bind mounts for sandbox (optional, e.g. /foo:/bar")
         ("homedir,H",
          value<std::string>(&sandboxHome)->default_value(""),
          "sandbox home directory (optional, must be within /home)")
         ("tempdir,T",
          value<std::string>(&sandboxTemp)->default_value(""),
          "sandbox temp directory (optional, must be within /tmp")
         ("command",
          value<std::vector<std::string> >(),
          "command and arguments");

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


   // parse mounts
   BOOST_FOREACH(const std::string& mount, mounts)
   {
      // validate format
      std::size_t colonPos = mount.find_first_of(':');
      if (colonPos == std::string::npos)
      {
         std::string errMsg = "Invalid format for mount: " + mount +
                             " (usage is /from:/to)";
         program_options::reportError(errMsg, ERROR_LOCATION);
         return ProgramStatus::exitFailure();
      }

      // extract from and to
      FilePath from = FilePath(mount.substr(0, colonPos));
      FilePath to = FilePath(mount.substr(colonPos + 1));

      // add mount
      mounts_.push_back(Mount(from, to));
   }

   // append home and tmp to mounts if specified
   if (!sandboxHome.empty())
      mounts_.push_back(Mount(FilePath(sandboxHome), FilePath("/home"), true));
   if (!sandboxTemp.empty())
      mounts_.push_back(Mount(FilePath(sandboxTemp), FilePath("/tmp"), true));


   // validate mounts
   BOOST_FOREACH(const Mount& mount, mounts_)
   {
      if (!mount.from.exists())
      {
         std::string errMsg = "Directory " + mount.from.absolutePath()
                              + " doesn't exist";
         program_options::reportError(errMsg, ERROR_LOCATION);
         return ProgramStatus::exitFailure();
      }

      if (!mount.to.exists())
      {
         std::string errMsg = "Directory " + mount.to.absolutePath()
                              + " doesn't exist";
         program_options::reportError(errMsg, ERROR_LOCATION);
         return ProgramStatus::exitFailure();
      }

      // verify that the 'to' masks the 'from' if requested
      else if (mount.maskRequired && !mount.from.isWithin(mount.to))
      {
         std::string errMsg = "Mount " + mount.from.absolutePath() +
                              " must be within " +
                              mount.to.absolutePath();
         program_options::reportError(errMsg, ERROR_LOCATION);
         return ProgramStatus::exitFailure();
      }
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

bool Options::hasMountTo(const FilePath& toPath) const
{
   BOOST_FOREACH(const Mount& mount, mounts_)
   {
      if (mount.to == toPath)
         return true;
   }
   return false;
}


} // namespace sandbox
