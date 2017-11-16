/*
 * ActivationOptions.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_OPTIONS_HPP
#define ACTIVATION_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace activation {

// singleton
class Options ;
Options& options();

enum class OutputFormat { AUTO, TEXT, JSON };

class Options : boost::noncopyable
{
private:
   Options() = default;
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   bool quiet() const { return quiet_; }
   std::string proxy() const { return proxy_; }
   std::string command() const { return command_; }
   std::string argument() const { return argument_; }
   bool userspace() const { return userspace_; }
   OutputFormat outputFormat() const { return outputFormat_; }
   void setOutputFormat(OutputFormat format) { outputFormat_ = format; }

private:
   bool quiet_ = false;
   std::string proxy_;
   std::string command_;
   std::string argument_;
   bool userspace_ = false;
   OutputFormat outputFormat_ = OutputFormat::AUTO;
};

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_OPTIONS_HPP

