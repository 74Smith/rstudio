/*
 * Util.cpp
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

#include <boost/format.hpp>

#include <core/system/Crypto.hpp>

#include <server_core/http/ConnectionContext.hpp>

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

void debugLog(boost::function<std::string()> func)
{
   if (!s_debug) return;

   LOG_DEBUG_MESSAGE(func());
}

void debugLog(const boost::shared_ptr<server_core::http::ConnectionContext>& context, boost::function<std::string()> func)
{
   if (!s_debug) return;

   // construct context information to log
   std::string contextStr = (boost::format("[%1%][%2%]") % context->id() % context->user()).str();
   std::string logStr = contextStr + " " + func();

   LOG_DEBUG_MESSAGE(logStr);
}

} // namespace util
} // namespace spawner
} // namespace rstudio

