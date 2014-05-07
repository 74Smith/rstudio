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

#include <core/system/Environment.hpp>

#include <session/SessionOptions.hpp>

#include <session/SessionModuleContext.hpp>

using namespace core ;

namespace session {
namespace overlay {

namespace {

std::string sessionRoute()
{
   return core::system::getenv("RSTUDIO_SESSION_ROUTE");
}

Error routeConfictError(int seconds, const ErrorLocation& location)
{
   return systemError(
      boost::system::errc::operation_in_progress,
      "Attempted to start R session on host "
      + sessionRoute() + " when a session has "
      "already been started for this user in the last " +
       safe_convert::numberToString(seconds) +
       " seconds. Aborting R session.",
      location);
}

Error detectRouteFileConflict(const FilePath& routeFile)
{
   if (routeFile.exists())
   {
      // Check the timestamp -- if a route file was written in the last 10
      // seconds then this could be a race condition -- abort the session.
      // we may abort too often in the case of rapidly switching sessions
      // from different load-balancer front ends who don't have a shared
      // routing cache, but on the other hand we'll aggressively prevent
      // multiple concurrent sessions (and potential data loss). better the
      // user see a transient error once in a blue moon than _ever_ lose
      // data due to session suspends clobbering each other
      std::time_t lastWrite = routeFile.lastWriteTime();
      double ageSeconds = date_time::secondsSinceEpoch() -
                          date_time::secondsSinceEpoch(lastWrite);
      if (ageSeconds <= 10)
         return routeConfictError(10, ERROR_LOCATION);

      // read the route
      std::string route;
      Error error = core::readStringFromFile(routeFile, &route);
      if (error)
         return error;
      boost::algorithm::trim(route);

      // is this a different route that another written in the last 30 seconds?
      // (define a slightly more aggressive window here because two routes
      // on different machines have less intrinsic protection against the
      // race condition)
      if (route != sessionRoute() && ageSeconds <= 30)
         return routeConfictError(30, ERROR_LOCATION);
   }

   return Success();
}

Error verifyRoute()
{
   // if a route was specified then confirm that it doesn't conflict
   // with a previously written route
   std::string route = sessionRoute();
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

Error removeRouteFile()
{
   using namespace module_context;
   FilePath routeFile = userScratchPath().childPath("session-route");
   return routeFile.removeIfExists();
}

void onShutdown(bool)
{
   Error error = removeRouteFile();
   if (error)
      LOG_ERROR(error);
}

} // anonymous namespace

Error initialize()
{
   Error error = verifyRoute();

   if (!error)
   {
      // signup for exit event to remove route file
      module_context::events().onShutdown.connect(onShutdown);
   }

   return error;
}

} // namespace overlay
} // namespace session
