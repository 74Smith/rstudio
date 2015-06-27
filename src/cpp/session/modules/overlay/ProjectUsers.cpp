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
#include <core/system/FileMode.hpp>
#include <core/ColorUtils.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/projects/SessionProjects.hpp>

#include <fstream>

#include "ProjectUsers.hpp"

#define kUserExt ".user"
#define kUserJoined "joined"
#define kUserLeft "left"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_users {

namespace {

// the file that represents our own user data, and its lock
FilePath s_userFile;
FileLock s_userFileLock;

// a map indicating the user data present in each known user file
std::map<FilePath, json::Value> s_userData;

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
   user["color"] = computeUserColor();

   // write the file
   std::ofstream userFile(s_userFile.absolutePath().c_str(), std::ios::out);
   json::write(user, userFile);
   userFile.close();

   // give the file looser permissions (so other users can attempt to verify
   // that we have its lock)
   error = core::system::changeFileMode(s_userFile,
                                        core::system::EveryoneReadWriteMode);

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

void enqueueUserEvent(const std::string& changeType,
                      const json::Value& userData)
{
   // successful, create and emit the client event
   json::Object event;
   event["change_type"] = changeType;
   event["user"] = userData;
   ClientEvent userEvent(client_events::kProjectUsersChanged, event);
   module_context::enqueClientEvent(userEvent);
}

void enqueueUserJoinedEvent(const FilePath& userFile)
{
   // don't emit events for our own file, or files that don't exist
   if (userFile == s_userFile || !userFile.exists())
      return;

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
      enqueueUserEvent(kUserJoined, userInfo);
      s_userData[userFile] = userInfo;
   }
   else
   {
      LOG_ERROR_MESSAGE("failed to parse JSON data in " +
                        userFile.absolutePath());
   }
}

void enqueueUserLeftEvent(const FilePath& userFile)
{
   std::map<FilePath, json::Value>::iterator it = s_userData.find(userFile);

   // ignore this request if we don't know the user it's paired with
   if (it == s_userData.end())
      return;

   // let the client know that the user's gone
   enqueueUserEvent(kUserLeft, it->second);
   s_userData.erase(it);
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
      FilePath path(changeEvents[i].fileInfo().absolutePath());
      if (changeEvents[i].type() == core::system::FileChangeEvent::FileAdded)
      {
         enqueueUserJoinedEvent(path);
      }
      else if (changeEvents[i].type() ==
               core::system::FileChangeEvent::FileRemoved)
      {
         enqueueUserLeftEvent(path);
      }
   }
}

bool userFilter(const core::FileInfo& fileInfo)
{
   FilePath filePath(fileInfo.absolutePath());
   return filePath.extensionLowerCase() == kUserExt;
}

// when the client initializes, replay the list of connected users
void onClientInit()
{
   for (std::map<FilePath, json::Value>::iterator it = s_userData.begin();
        it != s_userData.end();
        it++)
   {
      if (it->first.exists())
      {
         enqueueUserJoinedEvent(it->first);
      }
      else
      {
         s_userData.erase(it);
      }
   }
}

} // anonymous namespace

std::string computeUserColor()
{
   // use the session ID string to generate a random hue
   int hue = 0;
   std::string id = options().sessionScope().id();
   for (unsigned i = 0; i < id.length(); i ++)
   {
      hue = (hue + (id[i] * 13)) % 360;
   }

   // fix saturation and value so we always wind up with relatively saturated,
   // bright color
   color_utils::hsv hsv;
   hsv.s = 0.70;
   hsv.v = 0.90;
   hsv.h = hue;

   // convert to RGB and return as HTML
   return color_utils::rgb2html(color_utils::hsv2rgb(hsv));
}

Error initialize()
{
   using namespace rstudio::core;
   using namespace session::module_context;

   // this module is not useful outside a project
   if (!projects::projectContext().hasProject())
      return Success();

   module_context::events().onShutdown.connect(onShutdown);
   module_context::events().onClientInit.connect(onClientInit);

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
