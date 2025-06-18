/*
 * SandboxOptions.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#ifndef SANDBOX_OPTIONS_HPP
#define SANDBOX_OPTIONS_HPP

#include <string>
#include <vector>

#include <boost/utility.hpp>

#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace sandbox {

// singleton
class Options;
Options& options();

struct Mount
{
public:
   Mount()
      : maskRequired(false)
   {
   }

   Mount(const rstudio::core::FilePath& from,
         const rstudio::core::FilePath& to,
         bool writeable = true,
         bool maskRequired = false)
      : from(from), to(to), writeable(writeable), maskRequired(maskRequired)
   {
   }

   bool empty() const { return from.isEmpty(); }

   rstudio::core::FilePath from;
   rstudio::core::FilePath to;
   bool writeable;
   bool maskRequired;
};

class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable

public:
   core::ProgramStatus read(int argc, char * const argv[]);

   std::string username() const { return username_; }

   std::string groupname() const { return groupname_; }

   std::string pamProfile() const { return pamProfile_; }

   bool pamRequirePasswordPrompt() const { return pamRequirePasswordPrompt_; }

   bool unprivileged() const { return unprivileged_; }

   bool userns() const { return userns_; }

   const std::vector<Mount>& mounts() const { return mounts_; }

   bool hasMountTo(const rstudio::core::FilePath& toPath) const;

   std::string command() const { return command_; }
   std::vector<std::string> commandArgs() const { return commandArgs_; }

   core::FilePath workingDir() const
   {
      if (workingDir_.empty())
         return rstudio::core::FilePath();
      else
         return rstudio::core::FilePath(workingDir_);
   }

   std::string cgroup() const { return cgroup_; }

   std::string cpuLimit() const { return cpuLimit_; }
   std::string memoryLimit() const { return memoryLimit_; }

private:
   std::string username_;
   std::string groupname_;
   std::string pamProfile_;
   bool pamRequirePasswordPrompt_;
   bool unprivileged_;
   bool userns_;
   std::vector<Mount> mounts_;
   std::string command_;
   std::vector<std::string> commandArgs_;
   std::string workingDir_;
   std::string cgroup_;
   std::string cpuLimit_;
   std::string memoryLimit_;
};

} // namespace sandbox
} // namespace rstudio

#endif // SANDBOX_OPTIONS_HPP
