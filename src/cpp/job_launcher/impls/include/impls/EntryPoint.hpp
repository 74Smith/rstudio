/*
* EntryPoint.hpp
*
* Copyright (C) 2018 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_MAIN_UTILS_HPP
#define LAUNCHER_IMPLS_MAIN_UTILS_HPP

#include <string>

#include <boost/shared_ptr.hpp>

#include <core/ProgramStatus.hpp>

#include "ApiBase.hpp"
#include "FrameworkCommunicator.hpp"
#include "OptionsBase.hpp"

namespace rstudio {
namespace core {
class ProgramStatus;
}
}

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace entry_point {

// Does the following (in order):
//    1. Set up the syslogger
//    2. read options
//    3. enables debug logging
//    4. initialize the framework communicator
//    5. enable core dumps
core::ProgramStatus initialize(
   int argc,
   char **argv,
   const std::string &pluginName,
   OptionsBase *options,
   boost::shared_ptr<impls::FrameworkCommunicator> &comms);

// Does the following (in order):
//    1. register the signal handlers & ignore SIGPIPE
//    2. Initializes the API
//    3. Starts the framework communicator
//    4. runs until shutdown is requested
//    5. stops the framework communicator
int run(
   boost::shared_ptr<impls::ApiBase> api,
   boost::shared_ptr<impls::FrameworkCommunicator> comms);

} // namespace entry_point
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
