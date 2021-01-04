/*
 * LauncherProxyOptions.cpp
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

#include <boost/thread.hpp>

#include "LauncherProxyOptions.hpp"

namespace rstudio {
namespace job_launcher {
namespace utils {

using namespace rstudio::core;

Options& options()
{
   static Options instance;
   return instance;
}

core::ProgramStatus Options::read(int argc, char * const argv[], std::ostream& osWarnings)
{
   using namespace boost::program_options;

   options_description program("program");
   program.add_options()
      ("verify-ssl-certs",
          value<bool>(&verifySslCerts_)->default_value(true),
          "whether or not to enforce validation of ssl certificates when connecting to the api-url")
      ("port",
          value<std::string>(&port_)->default_value(""),
          "the listening port for the proxy");

   program_options::OptionsDescription description("rstudio-load-test");
   description.commandLine.add(program);

   // read configuration
   ProgramStatus status = program_options::read(description, argc, argv, false, true);
   if (status.exit())
      return status;

   return status;
}

} // namespace utils
} // namespace job_launcher
} // namespace rstudio

