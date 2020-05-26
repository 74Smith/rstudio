/*
 * LauncherLoadTestOptions.hpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#ifndef LAUNCHER_UTILS_LOAD_TEST_OPTIONS_HPP
#define LAUNCHER_UTILS_LOAD_TEST_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <shared_core/FilePath.hpp>
#include <core/ProgramOptions.hpp>
#include <core/ProgramStatus.hpp>

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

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
   virtual ~Options() {}
   core::ProgramStatus read(int argc,
                            char * const argv[],
                            std::ostream& osWarnings);

   unsigned int numThreads() const { return numThreads_; }
   unsigned int requestsPerSecond() const { return requestsPerSecond_; }
   unsigned int maxJobs() const { return maxJobs_; }
   std::string user() const { return user_; }
   bool verifySslCerts() const { return verifySslCerts_; }

private:
   unsigned int numThreads_;
   unsigned int requestsPerSecond_;
   unsigned int maxJobs_;
   std::string user_;
   bool verifySslCerts_;
};

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_UTILS_LOAD_TEST_OPTIONS_HPP



