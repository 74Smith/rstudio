/*
 * LauncherProxyOptions.hpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#ifndef LAUNCHER_UTILS_PROXY_OPTIONS_HPP
#define LAUNCHER_UTILS_PROXY_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <shared_core/FilePath.hpp>
#include <core/ProgramOptions.hpp>
#include <core/ProgramStatus.hpp>

namespace rstudio {
namespace job_launcher {
namespace utils {

// singleton
class Options;
Options& options();
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   virtual ~Options() {}
   core::ProgramStatus read(int argc,
                            char * const argv[],
                            std::ostream& osWarnings);

   bool verifySslCerts() const { return verifySslCerts_; }
   const std::string& port() const {return port_; }

private:
   bool verifySslCerts_;
   std::string port_;
};

} // namespace utils
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_UTILS_PROXY_OPTIONS_HPP
