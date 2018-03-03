/*
 * ActivationOptions.hpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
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
class Options;
Options& options();

enum class OutputFormat { AUTO, TEXT, JSON };

class Options : boost::noncopyable
{
private:
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   bool quiet() const { return quiet_; }
   std::string proxy() const { return proxy_; }
   std::string command() const { return command_; }
   std::string argument() const { return argument_; }
   void setUserspace(bool userspace) { userspace_ = userspace; }
   bool userspace() const { return userspace_; }
   OutputFormat outputFormat() const { return outputFormat_; }
   void setOutputFormat(OutputFormat format) { outputFormat_ = format; }
   std::string leaseToken() const { return leaseToken_; }

private:
   bool quiet_ = false;
   std::string proxy_;
   std::string command_;
   std::string argument_;
   bool userspace_ = false;
   OutputFormat outputFormat_ = OutputFormat::AUTO;
   std::string leaseToken_;
};

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_OPTIONS_HPP

