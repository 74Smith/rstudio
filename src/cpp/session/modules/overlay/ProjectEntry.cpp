/*
 * ProjectEntry.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#include "ProjectEntry.hpp"

#include <fstream>

#include <boost/foreach.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <core/DateTime.hpp>
#include <shared_core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>

#include <core/system/PosixUser.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/SessionScopes.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionWorkspaces.hpp>

#include <session/projects/SessionProjects.hpp>
#include <session/projects/SessionProjectSharing.hpp>

#include <sys/stat.h>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules { 
namespace project_sharing {

namespace {

Error createUserShareList(const FilePath& projectEntry, 
                          const std::vector<std::string>& userNames,
                          json::Value *pShareList)
{
   json::Array existingUsers;
   json::Array shareTimes;
   if (projectEntry.exists())
   {
      std::string contents;
      json::Value entryObj;

      // ignore errors here--it's okay if we can't read the file (or it's
      // empty/malformed) since we will safely reset all the share times below
      // if this happens
      readStringFromFile(projectEntry, &contents);
      if (!contents.empty() && !entryObj.parse(contents) &&
          entryObj.isObject())
      {
         json::readObject(entryObj.getObject(),
                          kProjectEntrySharedWith, &existingUsers,
                          kProjectEntryShareTimes, &shareTimes);
      }
   }

   // diff the user lists to discover new users
   std::vector<std::string> users, newUsers;
   existingUsers.toVectorString(users);
   std::sort(users.begin(), users.end());
   std::set_difference(
            userNames.begin(), userNames.end(), users.begin(), users.end(),
            std::back_inserter(newUsers));

   // add each user's share time
   BOOST_FOREACH(const std::string& user, newUsers)
   {
      // create the object representing this sharing event
      json::Object shareTime;
      shareTime[kProjectEntryShareUser] = user;
      shareTime[kProjectEntryShareTime] = static_cast<boost::int64_t>(
               date_time::millisecondsSinceEpoch());

      // check to see if the user already exists in the set and replace if
      // so (avoids multiple entries in the case where a user was deleted, then
      // added back)
      unsigned idx;
      for (idx = 0; idx < shareTimes.getSize(); idx++)
      {
         std::string userName;
         if (!shareTimes[idx].isObject())
            continue;
         json::readObject(shareTimes[idx].getObject(), kProjectEntryShareUser,
                          &userName);
         if (userName == user)
            break;
      }

      // add the sharing record
      if (idx >= shareTimes.getSize())
         shareTimes.push_back(shareTime);
      else
         shareTimes[idx] = shareTime;
   }

   *pShareList = shareTimes;

   return Success();
}

} // anonymous namespace


Error applyProjectEntry(const FilePath& projectEntry,
                        const std::vector<uid_t>& users,
                        const std::vector<std::string>& userNames)
{
   Error error;

   // if no users are present, we're done now; clean up the file
   if (userNames.empty())
   {
      error = projectEntry.removeIfExists();
      if (error)
         return error;
      return Success();
   }

   // create an updated sharing time list
   json::Value shareTimes;
   error = createUserShareList(projectEntry, userNames, &shareTimes);
   if (error)
      return error;

   // write an empty file (we won't fill it until we have permissions set)
   error = writeStringToFile(projectEntry, "");
   if (error)
      return error;

   // get the current user (for writing the updated by field)
   core::system::User currentUser;
   error = core::system::User::getCurrentUser(currentUser);
   if (error)
      return error;

   // get the username of the project owner
   FilePath projectPath = projects::projectContext().directory();
   core::system::User owner;
   struct stat st;
   if (::stat(projectPath.getAbsolutePath().c_str(), &st) == -1)
   {
      error = systemError(errno, ERROR_LOCATION);
      error.addProperty("path", projectPath);
      return error;
   }
   error = core::system::User::getUserFromIdentifier(st.st_uid, owner);
   if (error)
      return error;


   // create the data to write into the entryfile
   json::Object entry;
   entry[kProjectEntryDir] = projectPath.getAbsolutePath();
   entry[kProjectEntryFile] =
         projects::projectContext().file().getAbsolutePath();
   entry[kProjectEntryOwner] = owner.getUsername();
   entry[kProjectEntryUpdatedBy] = currentUser.getUsername();
   entry[kProjectEntrySharedWith] = json::toJsonArray(userNames);
   entry[kProjectEntryShareTimes] = shareTimes;

   // write the data into the entry file
   std::ofstream entryStream(projectEntry.getAbsolutePath().c_str(),
                             std::ios::out);
   entry.write(entryStream);
   entryStream.close();

   return Success();
}

Error ensureProjectEntryPath(FilePath* pEntryPath)
{
   // get the path 
   Error error = getProjectEntryPath(pEntryPath);
   if (error)
      return error;

   // initialize the project entry if necessary
   if (!pEntryPath->exists())
   {
      error = pEntryPath->ensureFile();
      if (error)
         return error;
      error = core::system::changeFileMode(*pEntryPath,
                                   core::system::UserReadWriteMode, false);
      if (error)
         return error;
   }

   return Success();
}

Error getProjectEntryPath(FilePath* pEntryPath)
{
   // ensure we have a place to put the entry file
   FilePath projectEntryDir =  session::workspaces::getSharedProjectsPath(
         FilePath(options().getOverlayOption(kSharedStoragePath)));
   if (!projectEntryDir.exists())
   {
      Error error = projectEntryDir.ensureDirectory();
      if (error)
         return error;

      // everyone needs to be able to read and write to this directory
      error = core::system::changeFileMode(projectEntryDir,
                          core::system::EveryoneReadWriteExecuteMode, true);
      if (error)
         return error;
   }

   // create the components of the file name (user id and project id)
   core::r_util::ProjectId projectId = session::projectToProjectId(
            options().userScratchPath(),
            FilePath(options().getOverlayOption(kSessionSharedStoragePath)),
            module_context::activeSession().project());

   // figure out where we should put this entry
   *pEntryPath = projectEntryDir.completePath(
            projectId.asString() + kProjectEntryExt);
   return Success();
}

} // namespace project_sharing
} // namespace modules
} // namespace session
} // namespace rstudio
