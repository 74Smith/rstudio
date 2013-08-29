/*
 * ActivationOptions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_OPTIONS_HPP
#define ACTIVATION_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

namespace core {
   class ProgramStatus;
}

namespace activation {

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

   bool userOnly() const { return userOnly_; }
   bool quiet() const { return quiet_; }
   std::string proxy() const { return proxy_.c_str(); }
   std::string command() const { return command_.c_str(); }
   std::string argument() const { return argument_.c_str(); }

private:
   bool quiet_;
   bool userOnly_;
   std::string proxy_;
   std::string command_;
   std::string argument_;
};

} // namespace activation

#endif // ACTIVATION_OPTIONS_HPP

