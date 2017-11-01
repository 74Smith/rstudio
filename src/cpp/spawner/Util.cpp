/*
 * Util.cpp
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

#include <boost/asio.hpp>
#include <boost/format.hpp>

#include <spawner/Routing.hpp>
#include <spawner/Util.hpp>

namespace rstudio {
namespace spawner {
namespace util {

namespace {

bool s_debug = false;

}

void enableDebugLogging(bool enabled)
{
   s_debug = enabled;
}

// logs verbose debug statements
// only builds the logging statement if debug logging is enabled
void debugLog(boost::function<std::string()> func)
{
   if (!s_debug) return;

   LOG_DEBUG_MESSAGE(func());
}

// helper debug log to automatically print important connection variables
void debugLog(const boost::shared_ptr<ConnectionContext>& context, boost::function<std::string()> func)
{
   if (!s_debug) return;

   // construct context information to log
   std::string contextStr = (boost::format("[%1%][%2%]") % context->id() % context->user()).str();
   std::string logStr = contextStr + " " + func();

   LOG_DEBUG_MESSAGE(logStr);
}

bool isIpAddress(const std::string& str)
{
   boost::system::error_code err;
   boost::asio::ip::address::from_string(str, err);
   return !err;
}

} // namespace util
} // namespace spawner
} // namespace rstudio

