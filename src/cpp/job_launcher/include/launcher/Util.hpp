/*
 * Util.hpp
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

#ifndef LAUNCHER_UTIL_HPP
#define LAUNCHER_UTIL_HPP

#include <boost/function.hpp>

#include "Routing.hpp"

namespace rstudio {
namespace job_launcher {
namespace util {

// logs verbose debug statements
// only builds the logging statement if debug logging is enabled
void debugLog(const boost::function<std::string()>& action);

// helper debug log to automatically print important connection variables
void debugLog(const boost::shared_ptr<RoutingConnectionContext>& context,
              const boost::function<std::string()>& action);

// helper debug log of an error object
void debugError(const core::Error& error);

// given an internal job ID, encode it into a user-facing job ID
bool encodeJobId(const std::string& cluster,
                 const std::string& jobId,
                 std::string* pEncoded);

// given a user-facing job ID, return the plugin's job ID
bool decodeJobId(const std::string& jobId,
                 std::string* pCluster,
                 std::string* pRealId);

} // namespace util
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_UTIL_HPP

