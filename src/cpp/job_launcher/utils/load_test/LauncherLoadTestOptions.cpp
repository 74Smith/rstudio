/*
 * LauncherLoadTestOptions.cpp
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

#include <boost/thread.hpp>

#include "LauncherLoadTestOptions.hpp"

namespace rstudio {
namespace job_launcher {
namespace utils {
namespace load_test {

using namespace rstudio::core;

Options& options()
{
   static Options instance ;
   return instance ;
}

core::ProgramStatus Options::read(int argc, char * const argv[], std::ostream& osWarnings)
{
   using namespace boost::program_options ;

   options_description program("program");
   program.add_options()
      ("num-threads",
          value<unsigned int>(&numThreads_)->default_value(
          std::max<unsigned int>(4, boost::thread::hardware_concurrency())),
          "total number of threads to use for the load test")
      ("requests-per-second",
          value<unsigned int>(&requestsPerSecond_)->default_value(50),
           "total requests per second to submit")
      ("max-jobs",
          value<unsigned int>(&maxJobs_)->default_value(100),
          "maximum amount of jobs to submit")
      ("user",
          value<std::string>(&user_)->default_value(""),
          "user to make requests as")
      ("verify-ssl-certs",
          value<bool>(&verifySslCerts_)->default_value(true),
          "whether or not to enforce validation of ssl certificates when connecting to the api-url");

   program_options::OptionsDescription description("rstudio-load-test");
   description.commandLine.add(program);

   // read configuration
   ProgramStatus status = program_options::read(description, argc, argv, false, true);
   if (status.exit())
      return status;

   return status;
}

} // namespace load_test
} // namespace utils
} // namespace job_launcher
} // namespace rstudio

