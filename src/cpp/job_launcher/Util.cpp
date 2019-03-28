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

#include <launcher/Util.hpp>

#include <boost/format.hpp>

#include <core/system/Crypto.hpp>

#include <launcher/Routing.hpp>

namespace rstudio {
namespace job_launcher {
namespace util {

void debugLog(const boost::function<std::string()>& func)
{
   LOG_DEBUG_ACTION(func);
}

void debugLog(const boost::shared_ptr<RoutingConnectionContext>& context, const boost::function<std::string()>& func)
{
   LOG_DEBUG_ACTION([=]()
   {
      // construct context information to log
      std::string contextStr = (boost::format("[%1%][%2%]") % context->id() % context->user().effectiveUser()).str();
      std::string logStr = contextStr + " " + func();
      return logStr;
   });
}

void debugError(const core::Error& error)
{
   std::ostringstream os;
   core::log::writeError(error, os);

   LOG_DEBUG_MESSAGE(os.str());
}

} // namespace util
} // namespace job_launcher
} // namespace rstudio

