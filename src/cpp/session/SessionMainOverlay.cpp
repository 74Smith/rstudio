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
#include <core/FileLock.hpp>
#include <core/FileSerializer.hpp>

#include <core/system/Environment.hpp>

#include <core/r_util/RSessionContext.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionRoute.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/SessionInvalidScope.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace session {
namespace overlay {

namespace {

SessionRoute sessionRoute()
{
   return session::routeFromString(
                        core::system::getenv("RSTUDIO_SESSION_ROUTE"));
}

FilePath sessionsFilePath(std::string name)
{
   // get the scope from the session options
   core::r_util::SessionScope scope = options().sessionContext().scope;

   // get the name of the file
   std::string file = r_util::sessionScopeFile(name, scope);

   // ensure we have a sessions dir
   FilePath sessionsDir = module_context::userScratchPath()
                                                       .childPath("sessions");
   Error error = sessionsDir.ensureDirectory();
   if (error)
      LOG_ERROR(error);

   // form the path
   FilePath filePath = sessionsDir.complete(file);
   error = filePath.parent().ensureDirectory();
   if (error)
      LOG_ERROR(error);

   return filePath;
}


FilePath sessionLockFilePath()
{
   return sessionsFilePath("session-lock");
}

FilePath sessionRouteFilePath()
{
   return sessionsFilePath("session-route");
}



Error acquireSessionLock()
{
   // get the lock file and it's time of creation
   FilePath lockFilePath = sessionLockFilePath();
   std::time_t lastWrite = lockFilePath.lastWriteTime();
   double ageSeconds = date_time::secondsSinceEpoch() -
                       date_time::secondsSinceEpoch(lastWrite);

   // is it locked?
   bool isLocked = FileLock::isLocked(lockFilePath);

   // if it is locked and was created within the last 30 seconds
   // then bail (another session is alive)
   if (isLocked && (ageSeconds <= 30))
   {
      SessionRoute route = sessionRoute();

      // return error, but mark as "expected" so that it isn't logged
      // (since errors of this type can occur in the normal course of
      // the request storm caused by suspend_for_restart)
      Error error = systemError(boost::system::errc::operation_in_progress,
                                "Attempting to start an R session on route "
                                "when another session is "
                                "already active. Aborting new R session.",
                                ERROR_LOCATION);
      error.addProperty("project", route.scope.project());
      error.addProperty("id", route.scope.id());
      error.addProperty("node", route.node);
      error.setExpected();
      return error;
   }

   // otherwise attempt to acquire the lock. note that we *could* have
   // a hard failure if the lock can't be acquired for some reason
   // (there is some evidence that this can occur if two different processes
   // enter this routine at the same time). this results in two R session
   // instances running at once (one basically stillborn) and log
   // chatter. if we always failed when not able to acquire the lock
   // we'd never have multiple R sessions but we'd leave ourselves open
   // to a zombie process holding the lock in perpetuity (exactly the
   // issue that the 30 second window above is designed to address)
   static FileLock s_sessionLock;
   Error error = lockFilePath.removeIfExists();
   if (error)
      LOG_ERROR(error);
   error = s_sessionLock.acquire(lockFilePath);
   if (error)
      LOG_ERROR(error);

   return Success();
}

Error routeConfictError(int seconds, const ErrorLocation& location)
{
   Error error = systemError(
      boost::system::errc::operation_in_progress,
      "Attempted to start R session on host when a session has "
      "already been started for this user in the last " +
       safe_convert::numberToString(seconds) +
       " seconds. Aborting R session.",
      location);

   SessionRoute route = sessionRoute();
   error.addProperty("project", route.scope.project());
   error.addProperty("id", route.scope.id());
   error.addProperty("node", route.node);
   return error;
}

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

      // Check the age of the file
      std::time_t lastWrite = routeFile.lastWriteTime();
      double ageSeconds = date_time::secondsSinceEpoch() -
                          date_time::secondsSinceEpoch(lastWrite);

      // is this a different route that another written in the last 30 seconds?
      if (route != sessionRoute().node && ageSeconds <= 30)
         return routeConfictError(30, ERROR_LOCATION);
   }

   return Success();
}

Error verifyRoute()
{
   // if a route was specified then confirm that it doesn't conflict
   // with a previously written route
   std::string route = sessionRoute().node;
   if (!route.empty())
   {
      // check for an existing route file that conflicts
      using namespace module_context;
      FilePath routeFile = sessionRouteFilePath();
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
   return sessionRouteFilePath().removeIfExists();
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
   // don't proceed if there is no session route
   if (sessionRoute().empty())
      return Success();

   // check for invalid session scope. if we have one then write a sentinel
   // file and exit with an error
   if (options().invalidScope())
   {
      // write file
      session::writeInvalidScope(options().sessionContext());

      // exit with error
      Error error = core::pathNotFoundError(ERROR_LOCATION);
      error.addProperty(
         "scope", r_util::urlPathForSessionScope(options().sessionScope()));
      return error;
   }

   // acquire the session lock
   Error error = acquireSessionLock();
   if (error)
      return error;

   // verify route (and signup for exit event to remove the route file)
   error = verifyRoute();
   if (!error)
      module_context::events().onShutdown.connect(onShutdown);

   // return error status
   return error;
}

} // namespace overlay
} // namespace session
} // namespace rstudio
