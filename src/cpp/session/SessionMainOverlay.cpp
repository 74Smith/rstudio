/*
 * SessionMainOverlay.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <core/Error.hpp>
#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>

#include <session/SessionOptions.hpp>

#include <session/SessionModuleContext.hpp>

using namespace core ;

namespace session {
namespace overlay {

namespace {

Error detectRouteFileConflict(const FilePath& routeFile)
{
   if (routeFile.exists())
   {
      // read the route
      std::string route;
      Error error = core::readStringFromFile(routeFile, &route);
      if (error)
         return error;
      boost::algorithm::trim(route);

      // is this a different route that another written in the last 30 seconds?
      if (route != session::options().route())
      {
         // if it is was written in the last 30 seconds then defer to it
         // (this is to prevent race conditions whereby more than one
         // session is started at the same time on a cluster)
         std::time_t lastWrite = routeFile.lastWriteTime();
         double ageSeconds = date_time::secondsSinceEpoch() -
                             date_time::secondsSinceEpoch(lastWrite);
         if (ageSeconds < 30)
         {
            return systemError(
               boost::system::errc::operation_in_progress,
               "Attempted to start R session on host "
               + session::options().route() + " when a session has "
               "already been started in the last 30 seconds on host "
                + route + ". Aborting R session.",
               ERROR_LOCATION);
         }
      }
   }

   return Success();
}

Error verifyRoute()
{
   // if a route was specified then confirm that it doesn't conflict
   // with a previously written route
   std::string route = session::options().route();
   if (!route.empty())
   {
      // check for an existing route file that conflicts
      using namespace module_context;
      FilePath routeFile = userScratchPath().childPath("session-route");
      Error error = detectRouteFileConflict(routeFile);
      if (error)
         return error;

      // write our route to the file
      error = core::writeStringToFile(routeFile, route);
      if (error)
      {
         error.addProperty("context", "writing session-route");
         return error;
      }
   }

   return Success();
}

} // anonymous namespace

Error initialize()
{
   return verifyRoute();
}

} // namespace overlay
} // namespace session
