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

namespace {

bool s_debug = false;
const char DELIM = ';';
const char * const OCCURRED_AT = "OCCURRED AT";

std::string cleanDelims(const std::string& source)
{
   std::string cleanTarget(source);
   std::replace(cleanTarget.begin(), cleanTarget.end(), DELIM, ' ');
   return cleanTarget;
}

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

void debugLog(const boost::shared_ptr<RoutingConnectionContext>& context,
              boost::function<std::string()> func)
{
   if (!s_debug) return;

   // construct context information to log
   std::string contextStr = (boost::format("[%1%][%2%]") % context->id() % context->user().effectiveUser()).str();
   std::string logStr = contextStr + " " + func();

   LOG_DEBUG_MESSAGE(logStr);
}

void debugError(const core::Error& error)
{
   if (!s_debug) return;

   // note: following logging code duplicated from Log.cpp
   // logging has been greatly refactored in 1.3 and this should not be needed
   // and should be removed on the 1.3 branch, opting to call the logging methods
   // exposed directly (i.e. writeError)
   const boost::system::error_code& ec = error.code();
   std::ostringstream errorStream;
   errorStream << "ERROR " << ec.category().name() << " error "
               << ec.value() << " (" << ec.message() << ")";

   // properties
   if ( !error.properties().empty() )
   {
      errorStream << " [" ;
      std::vector<std::pair<std::string,std::string> >::const_iterator
      it = error.properties().begin() ;
      errorStream << it->first << "=" << it->second ;
      ++it ;
      for ( ; it != error.properties().end(); ++it)
         errorStream << ", " << it->first << "=" << it->second ;
      errorStream << "]" ;
   }

   // clean delims and output
   std::ostringstream os;
   os << cleanDelims(errorStream.str());

   // location
   os << DELIM << " " << OCCURRED_AT << ": "
      << cleanDelims(error.location().asString());

   LOG_DEBUG_MESSAGE(os.str());
}

} // namespace util
} // namespace job_launcher
} // namespace rstudio

