/*
 * SandboxOptions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SANDBOX_OPTIONS_HPP
#define SANDBOX_OPTIONS_HPP

#include <string>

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

   std::string username() { return username_; }
   core::FilePath sandboxHome() { return sandboxHome_; }
   core::FilePath sandboxTemp() { return sandboxTemp_; }

private:
   std::string username_;
   core::FilePath sandboxHome_;
   core::FilePath sandboxTemp_;
};

} // namespace sandbox

#endif // SANDBOX_OPTIONS_HPP

