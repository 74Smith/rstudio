/*
 * ProjectUsers.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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
#include <core/FileLock.hpp>
#include <core/json/Json.hpp>
#include <core/FileSerializer.hpp>
#include <core/Exec.hpp>
#include <core/system/FileMonitor.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionModuleContext.hpp>

#include <fstream>

#include "ProjectUsers.hpp"

#define kUserExt ".user"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_users {

namespace {

// the file that represents our own user data
FilePath s_userFile;
FileLock s_userFileLock;

FilePath projectUserDir()
{
   return module_context::sharedScratchPath().complete("users");
}

Error initializeUserFile()
{
   // ensure we have a directory to host the user file
   Error error = projectUserDir().ensureDirectory();
   if (error)
      return error;

   // create the filename representing our session
   std::string sessionId = options().sessionScope().id();
   s_userFile = projectUserDir().complete(sessionId + kUserExt);

   // create a JSON object reprsenting our own user information
   json::Object user;
   user["username"] = options().userIdentity();
   user["session_id"] = sessionId;
   user["color"] = "#ff0000";

   // write the file
   std::ofstream userFile(s_userFile.absolutePath().c_str(), std::ios::out);
   json::write(user, userFile);
   userFile.close();

   // acquire a lock on it, so other user sessions will know it's connected
   // to a live session
   error = s_userFileLock.acquire(s_userFile);
   if (error)
   {
      // if we can't acquire a lock, we shouldn't fail startup--this just means
      // that other sessions won't know ours is live
      LOG_ERROR(error);
   }

   return Success();
}

void onShutdown(bool)
{
   if (s_userFile.exists())
   {
      Error error;
      // if our user file is locked, release it
      if (FileLock::isLocked(s_userFile))
      {
         error = s_userFileLock.release();
         if (error)
         {
            LOG_ERROR(error);
         }
      }

      // remove our user file
      error = s_userFile.remove();
      if (error)
      {
         LOG_ERROR(error);
      }
   }
}

void enqueueUserJoinedEvent(const FilePath& userFile)
{
   // read the JSON from the file
   std::string userJson;
   Error error =  readStringFromFile(userFile, &userJson);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // attempt to parse it into an object
   json::Value userInfo;
   if (json::parse(userJson, &userInfo))
   {
      // successful, create and emit the client event
      json::Object event;
      event["change_type"] = "joined";
      event["user"] = userInfo;
      ClientEvent userJoined(client_events::kProjectUsersChanged, event);
      module_context::enqueClientEvent(userJoined);
   }
   else
   {
      LOG_ERROR_MESSAGE("failed to parse JSON data in " +
                        userFile.absolutePath());
   }
}

void onFileMonitorRegistered(core::system::file_monitor::Handle,
                             const tree<core::FileInfo>& files)
{
   for (tree<core::FileInfo>::iterator it = files.begin();
        it != files.end();
        it++)
   {
      FilePath filePath(it->absolutePath());
      if (filePath.extensionLowerCase() == kUserExt)
      {
         // ensure that the user file is backed by an active process
         if (FileLock::isLocked(filePath))
         {
            enqueueUserJoinedEvent(filePath);
         }
         else
         {
            // if it's not locked, it's probably stale--possibly from a
            // crashed session. attempt to clean it up.
            Error error = filePath.remove();
            if (error)
               LOG_ERROR(error);
         }
      }
   }

   // now that we've read all of the others, create our own
   Error error = initializeUserFile();
   if (error)
      LOG_ERROR(error);
}

void onUserFilesChanged(
      const std::vector<core::system::FileChangeEvent>& changeEvents)
{
   for (unsigned i = 0; i < changeEvents.size(); i++)
   {
      if (changeEvents[i].type() == core::system::FileChangeEvent::FileAdded)
      {
         enqueueUserJoinedEvent(FilePath(
              changeEvents[i].fileInfo().absolutePath()));
      }
      else if (changeEvents[i].type() ==
               core::system::FileChangeEvent::FileRemoved)
      {
         // TODO: emit user-left event
      }
   }
}

bool userFilter(const core::FileInfo& fileInfo)
{
   FilePath filePath(fileInfo.absolutePath());
   return filePath.extensionLowerCase() == kUserExt;
}

} // anonymous namespace

Error initialize()
{
   using namespace rstudio::core;
   using namespace session::module_context;

   module_context::events().onShutdown.connect(onShutdown);

   Error error = projectUserDir().ensureDirectory();
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Could not create "  + projectUserDir().absolutePath() +
                        "; this user session will not be visible to others.");
   }
   else
   {
      core::system::file_monitor::Callbacks cb;
      cb.onRegistered = onFileMonitorRegistered;
      cb.onRegistrationError =  boost::bind(core::log::logError, _1,
                                            ERROR_LOCATION);
      cb.onFilesChanged = onUserFilesChanged;
      cb.onMonitoringError = boost::bind(core::log::logError, _1,
                                         ERROR_LOCATION);
      core::system::file_monitor::registerMonitor(projectUserDir(), true,
                                                  userFilter, cb);
   }

   return Success();
}


} // namespace project_users
} // namespace modules
} // namespace session
} // namespace rstudio
