/*
 * ProjectUsers.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#include <boost/foreach.hpp>

#include <server_core/DistributedEvents.hpp>
#include <core/Error.hpp>
#include <core/json/Json.hpp>
#include <core/FileSerializer.hpp>
#include <core/FileLock.hpp>
#include <core/Exec.hpp>
#include <core/system/FileMonitor.hpp>
#include <core/system/FileMode.hpp>
#include <core/system/FileScanner.hpp>
#include <core/ColorUtils.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/SessionPersistentState.hpp>
#include <session/projects/SessionProjects.hpp>
#include <session/SessionDistributedEvents.hpp>

#include <fstream>

#include <time.h>

#include "ProjectUsers.hpp"
#include "SessionCollabEdit.hpp"

#define kUserExt       ".user"
#define kSuspendedExt  ".suspended"
#define kLockExt       ".lock"
#define kUserJoined    "joined"
#define kUserLeft      "left"
#define kUserReplaced  "replaced"
#define kUserChanged   "changed"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_users {

namespace {

// the file that represents our own user data, and its lock
FilePath s_userFile;
FileLock& userFileLock()
{
   static boost::shared_ptr<FileLock> instance = FileLock::create();
   return *instance;
}

// a map indicating the user data present in each known user file
std::map<FilePath, json::Value> s_userData;

// the color representing this user session (cached)
std::string s_userColor;

// the session ID we're currently following (if any)
std::string s_followingSessionId;

FilePath projectUserDir()
{
   return module_context::sharedScratchPath().complete("users");
}

FilePath lockFileFromSentry(const FilePath& sentry)
{
   return sentry.parent().complete(sentry.stem() + kLockExt);
}

bool isSentryFileLive(const FilePath& sentry)
{
   // check to see if the file is still locked by its owning process
   if (userFileLock().isLocked(lockFileFromSentry(sentry)))
      return true;

   // it's not locked; attempt to remove it if we own it, and it's stale
   if (std::difftime(std::time(NULL), sentry.lastWriteTime()) > 60*60*24)
   {
      struct stat st;
      if (::stat(sentry.absolutePath().c_str(), &st) == 0 &&
          st.st_uid == ::geteuid())
      {
         // remove the sentry
         Error error = sentry.remove();
         if (error)
            LOG_ERROR(error);

         // remove the lockfile
         error = lockFileFromSentry(sentry).removeIfExists();
         if (error)
            LOG_ERROR(error);
      }
   }
   return false;
}

json::Object createUserData(const std::string& editFilePath,
                            const std::string& editFileId)
{
   json::Object user;
   user["username"] = options().userIdentity();
   user["session_id"] = options().sessionScope().id();
   user["client_id"] = persistentState().activeClientId();
   user["color"] = computeUserColor();
   user["currently_editing"] = editFilePath.empty() ? "" :
            module_context::resolveAliasedPath(editFilePath).absolutePath();
   user["current_edit_id"] = editFileId;
   user["last_seen"] = boost::numeric_cast<boost::uint64_t>(::time(0));
   user["time_since_last_seen"] = 0;
   return user;
}

void notifyUserFilePermissions()
{
   // when we create the files signaling our presence in the project, we change
   // their mode so other project users can access them, but this causes them to
   // lose their default (inherited) ACL from their parent, so we need to reset
   // that ACL after boot. this event triggers a call to the ACL helper binary
   // to rebuild or restore the files' ACLs.
   if (s_userFile.exists())
      module_context::events().onPermissionsChanged(s_userFile);
   if (lockFileFromSentry(s_userFile).exists())
      module_context::events().onPermissionsChanged(
            lockFileFromSentry(s_userFile));
}

Error writeUserFile(const std::string& editFilePath,
                    const std::string& editFileId)
{
   const std::string sessionId = options().sessionScope().id();
   bool createdUserFile = false;

   // create a JSON object reprsenting our own user information
   json::Object user = createUserData(editFilePath, editFileId);

   // if we have a suspended user file and no info about this session, we're
   // likely restoring a suspended session--copy relevant info from that file
   FilePath suspendedFile = projectUserDir().complete(
             sessionId + kSuspendedExt);
   if (editFilePath.empty() && suspendedFile.exists())
   {
      std::string userJson;
      Error error = readStringFromFile(suspendedFile, &userJson);
      if (!error)
      {
         json::Value userInfo;
         if (json::parse(userJson, &userInfo) &&
             userInfo.type() == json::ObjectType)
         {
            std::string path, id;
            error = json::readObject(userInfo.get_obj(),
                                     "currently_editing", &path,
                                     "current_edit_id", &id);
            if (!error)
            {
               // augment existing user file information with active file info
               user["currently_editing"] = path;
               user["current_edit_id"] = id;

               // let other sessions know which file we're editing
               collab::setCurrentlyEditing(path, id);
            }
         }
      }
      // clean up the suspend file
      error = suspendedFile.remove();
      if (error)
         LOG_ERROR(error);
   }

   // create the filename representing our session (if we haven't already)
   if (s_userFile.empty() || !s_userFile.exists())
   {
      // ensure we have a directory to host the user file
      Error error = projectUserDir().ensureDirectory();
      if (error)
         return error;

      s_userFile = projectUserDir().complete(sessionId + kUserExt);
      error = userFileLock().acquire(lockFileFromSentry(s_userFile));
      if (error)
         return error;

      // attempt to allow everyone to write this file (so they can attempt to
      // acquire a lock on it -- don't fail hard if this fails
      error = core::system::changeFileMode(lockFileFromSentry(s_userFile),
                                        core::system::EveryoneReadWriteMode);
      if (error)
      {
         LOG_ERROR(error);
      }

      createdUserFile = true;
   }

   // write the file
   std::ofstream userFile(s_userFile.absolutePath().c_str(), std::ios::out);
   json::write(user, userFile);
   userFile.close();

   // if we created the file, attempt to give it looser permissions so other
   // project users can read its contents
   if (createdUserFile)
   {
      Error error = core::system::changeFileMode(s_userFile,
                                        core::system::EveryoneReadWriteMode);

      if (error)
         return error;
   }

   // let other project sessions know our data's been updated
   emitDistributedProjectEvent(DistributedEvent(createdUserFile ?
                               DistEvtUserJoined :
                               DistEvtUserChanged,
                               user,
                               module_context::activeSession().id()));

   // schedule work to add the appropriate ACL to the user files; we can't 
   // do this until the project sharing module is fully online 
   if (createdUserFile)
   {
      module_context::scheduleDelayedWork(boost::posix_time::milliseconds(100), 
            boost::bind(notifyUserFilePermissions), true);
   }

   return Success();
}

void onShutdown(bool)
{
   if (s_userFile.exists())
   {
      // suspend the user file
      FilePath suspendedFile(projectUserDir().complete(
                              options().sessionScope().id() + kSuspendedExt));
      Error error = s_userFile.move(suspendedFile);
      if (error)
      {
         LOG_ERROR(error);
      }

      // release the lock on the user file
      error = userFileLock().release();
      if (error)
         LOG_ERROR(error);

      // our new sentry is the suspended file
      s_userFile = suspendedFile;
   }

   // let other project sessions know we're departing
   json::Object userData = createUserData("", "");
   emitDistributedProjectEvent(DistributedEvent(DistEvtUserLeft,
                                                userData,
                                                module_context::activeSession().id()));
}

void onQuit()
{
   Error error = s_userFile.removeIfExists();
   if (error)
      LOG_ERROR(error);
}

void enqueueUserEvent(const std::string& changeType,
                      const json::Value& userData)
{
   json::Object event;
   event["change_type"] = changeType;
   // wrap single values in an array if necessary for the client
   if (userData.type() != json::ArrayType)
   {
      json::Array arr;
      arr.push_back(userData);
      event["users"] = arr;
   }
   else
   {
      event["users"] = userData;
   }
   ClientEvent userEvent(client_events::kProjectUsersChanged, event);
   module_context::enqueClientEvent(userEvent);
}

void userDataFromFiles(const std::vector<FilePath>& userFiles,
                        json::Array* pUserData)
{
   BOOST_FOREACH(const FilePath& userFile, userFiles)
   {
      // don't emit events for our own file, or files that don't exist
      if (userFile == s_userFile || !userFile.exists())
         continue;

      // ensure the user data is attached to a live session
      if (isSentryFileLive(userFile))
      {
         // read the JSON from the file
         std::string userJson;
         Error error =  readStringFromFile(userFile, &userJson);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }

         // attempt to parse it into an object
         json::Value userInfo;
         if (json::parse(userJson, &userInfo) &&
             userInfo.type() == json::ObjectType)
         {
            // save user data locally
            s_userData[userFile] = userInfo;
            pUserData->push_back(userInfo);
         }
         else
         {
            LOG_ERROR_MESSAGE("failed to parse JSON data in " +
                              userFile.absolutePath());
         }
      }
   }
}


void collectInitialUserFiles()
{
   // collect all the files that may have user data
   std::vector<FilePath> userFiles, userDirFiles;
   Error error = projectUserDir().children(&userDirFiles);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   BOOST_FOREACH(const FilePath& userFile, userDirFiles)
   {
      if (userFile.extensionLowerCase() == kUserExt)
      {
         userFiles.push_back(userFile);
      }
   }

   // extract the user data from each file and emit to the client--note that
   // we need to do this even if no users are found, because we may need to
   // replace a stale user list on the client with an empty list
   json::Array userData;
   userDataFromFiles(userFiles, &userData);
   enqueueUserEvent(kUserReplaced, userData);

   // now that we've read all of the others, create our own
   error = writeUserFile("", "");
   if (error)
      LOG_ERROR(error);
}


void onDistributedEvent(const DistributedEvent& event)
{
   std::string eventType;
   if (event.type() == DistEvtUserJoined ||
       event.type() == DistEvtUserLeft)
   {
      std::string sessionId;

      // read the session ID from the new user and add to in-memory cache
      Error error = json::readObject(event.data(), "session_id", &sessionId);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         FilePath userPath = projectUserDir().complete(
                sessionId + kUserExt);
         if (event.type() == DistEvtUserJoined)
         {
            if (userPath.exists())
            {
               s_userData[userPath] = event.data();
            }
            else
            {
               LOG_WARNING_MESSAGE("Received join event for user with session " +
                                   sessionId + " but no corresponding file at " +
                                   userPath.absolutePath());
            }
            eventType = kUserJoined;
         }
         else if (event.type() == DistEvtUserLeft)
         {
            // erase our local knowledge of this user, if any
            std::map<FilePath, json::Value>::iterator it = s_userData.find(userPath);
            if (it != s_userData.end())
               s_userData.erase(it);

            eventType = kUserLeft;
         }
      }
   }
   else if (event.type() == DistEvtUserChanged)
      eventType = kUserChanged;
   else if (event.type() == DistEvtFollowStarted ||
            event.type() == DistEvtFollowEnded)
   {
      // let client know when another user follows or unfollows them
      ClientEvent followEvent(
               event.type() == DistEvtFollowStarted ?
                  client_events::kUserFollowStarted :
                  client_events::kUserFollowEnded, event.data());
      module_context::enqueClientEvent(followEvent);
      return;
   }
   else
   {
      // expected (not a distributed event we care about)
      return;
   }

   enqueueUserEvent(eventType, event.data());
}

// when the client initializes, replay the list of connected users
void onClientInit()
{
   json::Array userData;
   for (std::map<FilePath, json::Value>::iterator it = s_userData.begin();
        it != s_userData.end();
        it++)
   {
      if (it->first.exists())
      {
         userData.push_back(it->second);
      }
      else
      {
         s_userData.erase(it);
      }
   }

   if (!userData.empty())
   {
      enqueueUserEvent(kUserReplaced, userData);
   }
}

Error setCurrentlyEditing(const json::JsonRpcRequest& request,
                          json::JsonRpcResponse* )
{
   std::string path, id;
   Error error = json::readParams(request.params, &path, &id);
   if (error)
      return error;

   error = writeUserFile(path, id);

   // let other users know what file we're working on
   collab::setCurrentlyEditing(path, id);

   return error;
}

Error getProjectUser(const json::JsonRpcRequest& request,
                          json::JsonRpcResponse* pResponse)
{
   std::string sessionId;
   Error error = json::readParams(request.params, &sessionId);
   if (error)
      return error;

   // extract and parse the data for the user's session
   FilePath userFile = projectUserDir().complete(sessionId + kUserExt);
   std::string userContents;
   error = core::readStringFromFile(userFile, &userContents);
   if (error)
      return error;

   json::Value userData;
   if (!json::parse(userContents, &userData))
      return Error(json::errc::ParseError, ERROR_LOCATION);

   if (userData.type() == json::ObjectType)
   {
      json::Object userDataObj = userData.get_obj();

      // if we know when the user was last seen, compute the time since then
      // (we do this on the server to ensure that non-synchronized clocks on the
      // client won't skew results)
      json::Object::iterator it = userDataObj.find("last_seen");
      if (it != userDataObj.end())
      {
         json::Value lastSeen = (*it).value();
         if (lastSeen.type() == json::IntegerType)
         {
            userDataObj["time_since_last_seen"] =
                  boost::numeric_cast<boost::int64_t>(::time(0) -
                     static_cast<time_t>(lastSeen.get_int64()));
         }
      }

      // alias the path for the client
      it = userDataObj.find("currently_editing");
      if (it != userDataObj.end())
      {
         json::Value currentlyEditing = (*it).value();
         if (currentlyEditing.type() == json::StringType &&
             !currentlyEditing.get_str().empty())
         {
            userDataObj["currently_editing"] =
                  module_context::createAliasedPath(
                     FilePath(currentlyEditing.get_str()));
         }
      }

      userData = userDataObj;
   }

   pResponse->setResult(userData);
   return Success();
}

Error setFollowingUser(const json::JsonRpcRequest& request,
                       json::JsonRpcResponse*)
{
   // read the ID of the user session we're following (will be an empty string
   // when we stop following)
   std::string sessionId;
   Error error = json::readParams(request.params, &sessionId);
   if (error)
      return error;

   // if we already think we're following this user, do nothing
   if (s_followingSessionId == sessionId)
      return Success();

   json::Object eventData = createUserData("", "");

   if (!s_followingSessionId.empty())
   {
      // if we were already following someone, let them know we're not
      // following them any more
      emitDistributedSessionEvent(s_followingSessionId, DistributedEvent(DistEvtFollowEnded,
                                                                         eventData,
                                                                         module_context::activeSession().id()));
   }

   if (!sessionId.empty())
   {
      // if we're following someone now, let them know
      emitDistributedSessionEvent(sessionId, DistributedEvent(DistEvtFollowStarted,
                                                              eventData,
                                                              module_context::activeSession().id()));
   }

   s_followingSessionId = sessionId;

   return Success();
}

std::string colorFromSessionId()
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
   return color_utils::rgbToHTML(color_utils::hsvToRGB(hsv));
}

std::string assignUserColor()
{
   // start by seeing which colors have already been used
   tree<FileInfo> projectUserFiles;
   core::system::FileScannerOptions fsoOptions;
   fsoOptions.recursive = false;
   Error error = core::system::scanFiles(
            core::toFileInfo(projectUserDir()),
            fsoOptions, &projectUserFiles);
   if (error)
   {
      // if we can't ascertain what colors other users have, generate a random
      // color
      LOG_ERROR(error);
      return colorFromSessionId();
   }

   std::vector<std::string> assignedColors;
   for (tree<FileInfo>::iterator it = projectUserFiles.begin();
        it != projectUserFiles.end(); it++)
   {
      // ignore files without the proper extension
      FilePath projectUserFile(it->absolutePath());
      if (projectUserFile.extensionLowerCase() != kUserExt &&
          projectUserFile.extensionLowerCase() != kSuspendedExt)
         continue;

      // extract JSON data from file
      std::string contents;
      error = core::readStringFromFile(FilePath(it->absolutePath()), &contents);
      if (error || contents.empty())
         continue;
      json::Value entryVal;
      if (!json::parse(contents, &entryVal))
         continue;
      if (entryVal.type() != json::ObjectType)
         continue;

      // find this user's color
      const json::Object& entry = entryVal.get_obj();
      json::Object::iterator entryIt = entry.find("color");
      if (entryIt == entry.end())
         continue;
      json::Value colorVal = (*entryIt).value();
      if (colorVal.type() != json::StringType)
         continue;

      // if we found our own file, just re-use the color
      if (projectUserFile.stem() == options().sessionScope().id())
         return colorVal.get_str();

      // someone else's color; save it
      assignedColors.push_back(colorVal.get_str());
   }

   // we don't already have a color, so we need to pick one. this is the default
   // palette of colors from which user colors are chosen; all these colors are
   // relatively distinct and bright
   const char* colors[] =
   {
      "#e545e6", "#e57a45", "#cccc3d", "#e645b0",
      "#45e6e6", "#b045e6", "#9ccc3d", "#45e6b0",
      "#e6b045", "#45b0e6", "#3dcc4d"
   };
   const unsigned numColors = sizeof(colors)/sizeof(colors[0]);

   // use the username to select an initial color from the palette--this will
   // give a user the same color across their sessions with other users and even
   // servers in most cases
   unsigned colorSeed = 0;
   std::string username = options().userIdentity();
   for (unsigned i = 0; i < username.length(); i++)
   {
      colorSeed += username.at(i);
   }

   // salt a bit to account for short usernames
   colorSeed *= 173;

   // walk through the list to find an unused color
   for (unsigned i = 0; i < numColors; i++)
   {
      std::string candidate = colors[(colorSeed + i) % numColors];
      std::vector<std::string>::iterator it = std::find(
               assignedColors.begin(), assignedColors.end(), candidate);
      if (it == assignedColors.end())
         return candidate;
   }

   // couldn't find unassigned color; generate a random one
   return colorFromSessionId();
}

} // anonymous namespace


std::string computeUserColor()
{
   // compute this user's color if we don't already know it
   if (s_userColor.empty())
      s_userColor = assignUserColor();
   return s_userColor;
}

int numCollaborators()
{
   return s_userData.size();
}

// delete the user file and re-create it with the same contents; we do this after sharing the
// project so that our user file will inherit the new default ACL mask from the /shared/ directory.
Error resetUserFile()
{
   if (!s_userFile.exists())
      // no work to do since we don't have a user file
      return Success();
      
   std::string contents;
   Error error = core::readStringFromFile(s_userFile, &contents);
   if (error)
      return error;

   error = s_userFile.remove();
   if (error)
      return error;

   return core::writeStringToFile(s_userFile, contents);
}

Error initialize()
{
   using namespace rstudio::core;
   using namespace session::module_context;

   // this module is not useful outside a project
   if (!projects::projectContext().hasProject())
      return Success();

   // nor is it useful if project sharing is disabled
   if (!options().projectSharingEnabled())
      return Success();

   module_context::events().onShutdown.connect(onShutdown);
   module_context::events().onQuit.connect(onQuit);
   module_context::events().onClientInit.connect(onClientInit);
   module_context::events().onDistributedEvent.connect(onDistributedEvent);

   Error error = projectUserDir().ensureDirectory();
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Could not create "  + projectUserDir().absolutePath() +
                        "; this user session will not be visible to others.");
   }
   else
   {
      collectInitialUserFiles();
   }

   ExecBlock initBlock;
   initBlock.addFunctions()
      (bind(registerRpcMethod, "set_currently_editing", setCurrentlyEditing))
      (bind(registerRpcMethod, "get_project_user", getProjectUser))
      (bind(registerRpcMethod, "set_following_user", setFollowingUser));

   return initBlock.execute();
}


} // namespace project_users
} // namespace modules
} // namespace session
} // namespace rstudio
