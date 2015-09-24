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

#include <boost/foreach.hpp>

#include <core/Error.hpp>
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

#include <time.h>

#include "ProjectUsers.hpp"

#define kUserExt      ".user"
#define kSuspendedExt ".suspended"
#define kUserJoined    "joined"
#define kUserLeft      "left"
#define kUserReplaced  "replaced"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_users {

namespace {

// the file that represents our own user data, and its lock
FilePath s_userFile;

// a map indicating the user data present in each known user file
std::map<FilePath, json::Value> s_userData;

FilePath projectUserDir()
{
   return module_context::sharedScratchPath().complete("users");
}

Error writeUserFile(const std::string& editFilePath)
{
   std::string sessionId = options().sessionScope().id();
   bool createdUserFile = false;

   // create a JSON object reprsenting our own user information
   json::Object user;
   user["username"] = options().userIdentity();
   user["session_id"] = sessionId;
   user["color"] = computeUserColor();
   user["pid"] = core::system::currentProcessId();
   user["currently_editing"] = editFilePath.empty() ? "" :
            module_context::resolveAliasedPath(editFilePath).absolutePath();
   user["last_seen"] = boost::numeric_cast<boost::uint64_t>(::time(0));
   user["time_since_last_seen"] = 0;

   // if we have a suspended user file and no info about this session, we're
   // likely restoring a suspended session--copy relevant info from that file
   FilePath suspendedFile = projectUserDir().complete(
            sessionId + kSuspendedExt);
   if (editFilePath.empty() && suspendedFile.exists())
   {
      std::string userJson;
      Error error =  readStringFromFile(suspendedFile, &userJson);
      if (!error)
      {
         json::Value userInfo;
         if (json::parse(userJson, &userInfo) &&
             userInfo.type() == json::ObjectType)
         {
            json::Object userObj = userInfo.get_obj();
            json::Object::iterator it = userObj.find("currently_editing");
            if (it != userObj.end())
            {
               json::Value editingPath = it->second;
               if (editingPath.type() == json::StringType)
               {
                  user["currently_editing"] = editingPath.get_str();
               }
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
      s_userFile = suspendedFile;
   }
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
         return;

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
         json::Object userObject = userInfo.get_obj();
         json::Object::iterator it = userObject.find("pid");
         if (it != userObject.end() && it->second.type() == json::IntegerType)
         {
            int pid = it->second.get_int();
            if (FilePath("/proc/" + boost::lexical_cast<std::string>(pid))
                .exists())
            {
               // save user data locally
               s_userData[userFile] = userInfo;
               pUserData->push_back(userInfo);
            }
            else
            {
               // this looks like a stale file--we know what pid it refers to
               // and we know that pid isn't running. attempt to clean it up
               // (it's okay if this doesn't work, as other sessions will also
               // ignore it)
               userFile.remove();
            }
         }
      }
      else
      {
         LOG_ERROR_MESSAGE("failed to parse JSON data in " +
                           userFile.absolutePath());
      }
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
   // collect all the files that may have user data
   std::vector<FilePath> userFiles;
   for (tree<core::FileInfo>::iterator it = files.begin();
        it != files.end();
        it++)
   {
      FilePath filePath(it->absolutePath());
      if (filePath.extensionLowerCase() == kUserExt)
      {
         userFiles.push_back(filePath);
      }
   }

   // extract the user data from each file and emit to the client--note that
   // we need to do this even if no users are found, because we may need to
   // replace a stale user list on the client with an empty list
   json::Array userData;
   userDataFromFiles(userFiles, &userData);
   enqueueUserEvent(kUserReplaced, userData);

   // now that we've read all of the others, create our own
   Error error = writeUserFile("");
   if (error)
      LOG_ERROR(error);
}

void onUserFilesChanged(
      const std::vector<core::system::FileChangeEvent>& changeEvents)
{
   std::vector<FilePath> usersJoining;
   for (unsigned i = 0; i < changeEvents.size(); i++)
   {
      FilePath path(changeEvents[i].fileInfo().absolutePath());
      if (changeEvents[i].type() == core::system::FileChangeEvent::FileAdded)
      {
         usersJoining.push_back(path);
      }
      else if (changeEvents[i].type() ==
               core::system::FileChangeEvent::FileRemoved)
      {
         enqueueUserLeftEvent(path);
      }
   }
   json::Array joiningUsers;
   userDataFromFiles(usersJoining, &joiningUsers);
   if (!joiningUsers.empty())
      enqueueUserEvent(kUserJoined, joiningUsers);
}

bool userFilter(const core::FileInfo& fileInfo)
{
   FilePath filePath(fileInfo.absolutePath());
   return filePath.extensionLowerCase() == kUserExt;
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
   std::string path;
   Error error = json::readParams(request.params, &path);
   if (error)
      return error;

   return writeUserFile(path);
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
         json::Value lastSeen = it->second;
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
         json::Value currentlyEditing = it->second;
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
   module_context::events().onQuit.connect(onQuit);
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

   ExecBlock initBlock;
   initBlock.addFunctions()
      (bind(registerRpcMethod, "set_currently_editing", setCurrentlyEditing))
      (bind(registerRpcMethod, "get_project_user", getProjectUser));

   return initBlock.execute();
}


} // namespace project_users
} // namespace modules
} // namespace session
} // namespace rstudio
