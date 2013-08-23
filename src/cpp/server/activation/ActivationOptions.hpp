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


private:

};

} // namespace activation

#endif // ACTIVATION_OPTIONS_HPP

