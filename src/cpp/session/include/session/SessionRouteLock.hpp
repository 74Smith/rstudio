/*
 * SessionRouteLock.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef SESSION_ROUTE_LOCK_HPP
#define SESSION_ROUTE_LOCK_HPP

#include <string>

#include <boost/function.hpp>
#include <boost/noncopyable.hpp>
#include <boost/algorithm/string/trim.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <core/Log.hpp>
#include <core/DateTime.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/FileLock.hpp>

#include <core/system/Environment.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionRoute.hpp>

namespace rstudio {
namespace session {

namespace {

core::Error removeFile(const core::FilePath& filePath)
{
   return filePath.removeIfExists();
}

} // anonymous namespace

inline SessionRoute sessionRoute()
{
   return session::routeFromString(
                        core::system::getenv(kRStudioSessionRoute));
}

class SessionRouteLock : boost::noncopyable
{
public:
   SessionRouteLock(const core::FilePath& userScratchPath,
                    const core::r_util::SessionScope& scope)
      : userScratchPath_(userScratchPath), scope_(scope)
   {
   }
   
private:
   
   core::FileLock& sessionLock()
   {
      static boost::shared_ptr<core::FileLock> instance = core::FileLock::createDefault();
      return *instance;
   }
   
public:

   core::Error acquire()
   {
      using namespace rstudio::core;

      // get the lock file and it's time of creation
      FilePath lockFilePath = sessionLockFilePath();
      std::time_t lastWrite = lockFilePath.getLastWriteTime();
      double ageSeconds = date_time::secondsSinceEpoch() -
                          date_time::secondsSinceEpoch(lastWrite);
      
      // is it locked?
      bool isLocked = sessionLock().isLocked(lockFilePath);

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
      Error error = lockFilePath.removeIfExists();
      if (error)
         LOG_ERROR(error);
      error = sessionLock().acquire(lockFilePath);
      if (error)
         LOG_ERROR(error);

      return Success();
   }

   core::Error verifyRoute()
   {
      using namespace rstudio::core;

      // if a route was specified then confirm that it doesn't conflict
      // with a previously written route
      std::string route = sessionRoute().node;
      if (!route.empty())
      {
         // check for an existing route file that conflicts
         FilePath routeFile = sessionRouteFilePath();
         Error error = detectRouteFileConflict(routeFile);
         if (error)
            return error;

         // write our route to the file
         error = core::writeStringToFile(routeFile, route);
         if (error)
         {
            error.addProperty("context", "writing session-host-route");
            return error;
         }
      }

      return Success();
   }


   core::Error removeRoute()
   {
      return removeFile(sessionRouteFilePath());
   }

   boost::function<core::Error()> removeRouteFunction()
   {
      core::FilePath routeFilePath = sessionRouteFilePath();
      return boost::bind(removeFile, routeFilePath);

   }

private:

   core::Error detectRouteFileConflict(const core::FilePath& routeFile)
   {
      using namespace rstudio::core;

      if (routeFile.exists())
      {
         // read the route
         std::string route;
         Error error = core::readStringFromFile(routeFile, &route);
         if (error)
            return error;
         boost::algorithm::trim(route);

         // Check the age of the file
         std::time_t lastWrite = routeFile.getLastWriteTime();
         double ageSeconds = date_time::secondsSinceEpoch() -
                             date_time::secondsSinceEpoch(lastWrite);

         // is this a different route that another written in the last 30 seconds?
         if (route != sessionRoute().node && ageSeconds <= 30)
            return routeConfictError(30, ERROR_LOCATION);
      }

      return Success();
   }

   core::Error routeConfictError(int seconds,
                                 const core::ErrorLocation& location)
   {
      using namespace rstudio::core;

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

   core::FilePath sessionLockFilePath()
   {
      return sessionsFilePath("session-lock");
   }

   core::FilePath sessionRouteFilePath()
   {
      return sessionsFilePath("session-host-route");
   }

   core::FilePath sessionsFilePath(std::string name)
   {
      using namespace rstudio::core;

      // get the name of the file
      std::string file = r_util::sessionScopeFile(name, scope_);

      // ensure we have a sessions dir
      FilePath sessionsDir = userScratchPath_.completeChildPath("sessions");
      Error error = sessionsDir.ensureDirectory();
      if (error)
         LOG_ERROR(error);

      // form the path
      FilePath filePath = sessionsDir.completePath(file);
      error = filePath.getParent().ensureDirectory();
      if (error)
         LOG_ERROR(error);

      return filePath;
   }

private:
   core::FilePath userScratchPath_;
   core::r_util::SessionScope scope_;
};

}  // namespace session
}  // namespace rstudio

#endif // SESSION_ROUTE_LOCK_HPP

