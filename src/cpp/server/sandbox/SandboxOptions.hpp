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
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   std::string username() const { return username_; }
   core::FilePath sandboxHome() const { return sandboxHome_; }
   core::FilePath sandboxTemp() const { return sandboxTemp_; }

   std::string command() const { return command_; }
   std::vector<std::string> commandArgs() const { return commandArgs_; }

private:
   std::string username_;
   core::FilePath sandboxHome_;
   core::FilePath sandboxTemp_;
   std::string command_;
   std::vector<std::string> commandArgs_;
};

} // namespace sandbox

#endif // SANDBOX_OPTIONS_HPP

