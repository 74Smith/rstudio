/*
 * Util.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_UTIL_HPP
#define SPAWNER_UTIL_HPP

#include <boost/function.hpp>

namespace rstudio {
namespace spawner {

class ConnectionContext;

namespace util {

void enableDebugLogging(bool enabled);

// logs verbose debug statements
// only builds the logging statement if debug logging is enabled
void debugLog(boost::function<std::string()>);

// helper debug log to automatically print important connection variables
void debugLog(const boost::shared_ptr<ConnectionContext>&, boost::function<std::string()>);

// determines if the given string is a well-formed IP address
bool isIpAddress(const std::string& addr);

} // namespace util
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_UTIL_HPP

