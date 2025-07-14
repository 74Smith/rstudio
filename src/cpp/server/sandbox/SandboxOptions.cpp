/*
 * SandboxOptions.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include "SandboxOptions.hpp"

#include <boost/foreach.hpp>
#include <boost/algorithm/string.hpp>

#include <shared_core/FilePath.hpp>
#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace sandbox {

Options& options()
{
   static Options instance;
   return instance;
}

ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options;

   // sandbox options
   std::vector<std::string> mounts;
   options_description sandbox("sandbox");
   sandbox.add_options()
         ("username,U",
          value<std::string>(&username_),
          "switch to username in sandbox")
          ("groupname,G",
          value<std::string>(&groupname_)
                     ->default_value(""),
          "set the effective group in sandbox")
         ("pam-profile,P",
          value<std::string>(&pamProfile_)
                     ->default_value(""),
          "name of PAM profile (optional)")
         ("pam-require-password-prompt",
          value<bool>(&pamRequirePasswordPrompt_)
                     ->default_value(true),
          "whether to require the default Password: prompt before sending password via PAM")
         ("unprivileged,u",
          bool_switch(&unprivileged_),
          "Run in unprivileged mode.")
         ("userns",
          bool_switch(&userns_),
          "Create a user namespace")
           ("mount,M",
          value<std::vector<std::string> >(&mounts)
                     ->default_value(std::vector<std::string>(), "")
                     ->composing(),
          "bind mounts for sandbox (optional, /foo:/bar[:ro]")
         ("command",
          value<std::vector<std::string> >(),
          "command and arguments")
         ("workingdir,W",
          value<std::string>(&workingDir_)->default_value(""),
          "sandbox working directory (default is /)")
         ("cgroup",
          value<std::string>(&cgroup_)->default_value(""),
          "launch command in specified pre-existing cgroup")
         ("cpuLimit",
          value<std::string>(&cpuLimit_)->default_value(""),
          "number of cpus limit as a floating point number")
         ("memoryLimit",
          value<std::string>(&memoryLimit_)->default_value(""),
          "specifies 'max-memory-kb' or high-memory-kb:max-memory-kb for setting cgroup mem.high and mem.max");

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

   // validate mounts
   // note: directory existence check is deferred until after we have potentially
   // regained root privilege to ensure hidden directories can be checked
   BOOST_FOREACH(const Mount& mount, mounts_)
   {
      // verify that the 'to' masks the 'from' if requested
      if (mount.maskRequired && !mount.from.isWithin(mount.to))
      {
         std::string errMsg = "Mount " + mount.from.getAbsolutePath() +
                              " must be within " +
                              mount.to.getAbsolutePath();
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
