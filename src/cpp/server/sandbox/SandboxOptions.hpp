/*
 * SandboxOptions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SANDBOX_OPTIONS_HPP
#define SANDBOX_OPTIONS_HPP

#include <string>
#include <vector>

#include <boost/utility.hpp>

#include <core/FilePath.hpp>

namespace core {
   class ProgramStatus;
}

namespace sandbox {

// singleton
class Options ;
Options& options();   

struct Mount
{
public:
   Mount()
      : maskRequired(false)
   {
   }

   Mount(const core::FilePath& from,
         const core::FilePath& to,
         bool writeable = true,
         bool maskRequired = false)
      : from(from), to(to), writeable(writeable), maskRequired(maskRequired)
   {
   }

   bool empty() const { return from.empty(); }

   core::FilePath from;
   core::FilePath to;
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

   const std::vector<Mount>& mounts() const { return mounts_; }

   bool hasMountTo(const core::FilePath& toPath) const;

   std::string command() const { return command_; }
   std::vector<std::string> commandArgs() const { return commandArgs_; }

   core::FilePath workingDir() const
   {
      if (workingDir_.empty())
         return core::FilePath();
      else
         return core::FilePath(workingDir_);
   }

private:
   std::string username_;
   std::vector<Mount> mounts_;
   std::string command_;
   std::vector<std::string> commandArgs_;
   std::string workingDir_;
};

} // namespace sandbox

#endif // SANDBOX_OPTIONS_HPP

