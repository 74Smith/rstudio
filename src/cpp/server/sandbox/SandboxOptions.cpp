/*
 * SandboxOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "SandboxOptions.hpp"

#include <boost/foreach.hpp>
#include <boost/algorithm/string.hpp>

#include <core/FilePath.hpp>
#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>

using namespace rstudio::core ;

namespace rstudio {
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
          "bind mounts for sandbox (optional, /foo:/bar[:ro]")
         ("homedir,H",
          value<std::string>(&sandboxHome)->default_value(""),
          "sandbox home directory (optional, must be within /home)")
         ("tempdir,T",
          value<std::string>(&sandboxTemp)->default_value(""),
          "sandbox temp directory (optional, must be within /tmp")
         ("command",
          value<std::vector<std::string> >(),
          "command and arguments")
         ("workingdir,W",
          value<std::string>(&workingDir_)->default_value(""),
          "sandbox working directory (default is / or homedir if specified)");

   // define program options (allow arbitrary positional args at the end)
   program_options::OptionsDescription optionsDesc("rsandbox");
   optionsDesc.commandLine.add(sandbox);
   optionsDesc.positionalOptions.add("command", -1);

   // read options
   ProgramStatus status = rstudio::core::program_options::read(optionsDesc,
                                                      argc,
                                                      argv,
                                                      &commandArgs_);
   if (status.exit())
      return status;


   // parse mounts
   BOOST_FOREACH(const std::string& mount, mounts)
   {
      // parse out fields
      std::vector<std::string> flds;
      boost::algorithm::split(flds, mount, boost::algorithm::is_any_of(":"));
      if (flds.size() < 2 ||
          flds.size() > 3 ||
          (flds.size() == 3 && flds[2] != "ro"))
      {
         std::string errMsg = "Invalid format for mount: " + mount +
                             " (usage is /from:/to[:ro])";
         program_options::reportError(errMsg, ERROR_LOCATION);
         return ProgramStatus::exitFailure();
      }

      // extract from, to, and readonly
      FilePath from = FilePath(flds[0]);
      FilePath to = FilePath(flds[1]);
      bool readOnly = flds.size() == 3 && flds[2] == "ro";

      // add mount
      mounts_.push_back(Mount(from, to, !readOnly));
   }

   // append home and tmp to mounts if specified
   if (!sandboxHome.empty())
      mounts_.push_back(Mount(FilePath(sandboxHome),
                              FilePath("/home"),
                              true,
                              true));
   if (!sandboxTemp.empty())
      mounts_.push_back(Mount(FilePath(sandboxTemp),
                              FilePath("/tmp"),
                              true,
                              true));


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
} // namespace rstudio
