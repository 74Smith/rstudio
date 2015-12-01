/*
 * ProjectSharing.cpp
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

#include <fstream>

#include <core/Error.hpp>
#include <core/Exec.hpp>
#include <core/FileSerializer.hpp>
#include <core/collection/Tree.hpp>

#include <core/system/FileScanner.hpp>
#include <core/system/PosixUser.hpp>

#include <core/http/LocalStreamBlockingClient.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/SessionScopes.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/projects/SessionProjects.hpp>
#include <session/projects/SessionProjectSharing.hpp>
#include <session/SessionClientEvent.hpp>

#include <acls/AclsConstants.hpp>

#include <sys/stat.h>
#include <pwd.h>
#include <stdio.h>

#include "ProjectSharing.hpp"
#include "ServerRpc.hpp"
#include "DistributedEvents.hpp"

#define SHARING_SETTINGS_FILE "project-user-list"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_sharing {
namespace {

std::string s_aclSharedSecret;

void getUidsFromNames(const std::vector<std::string>& users,
                      std::vector<uid_t> *pUids)
{
   for (unsigned i = 0; i < users.size(); i++)
   {
      core::system::user::User user;
      Error error = core::system::user::userFromUsername(users[i], &user);
      if (error)
         LOG_ERROR(error);
      else
         pUids->push_back(user.userId);
   }
}

FilePath sharedUsersPath()
{
   return projects::projectContext().sharedScratchPath().complete(
            SHARING_SETTINGS_FILE);
}

FilePath sharedProjectsPath()
{
   return FilePath(options().getOverlayOption(kSharedStoragePath)).complete(
         kProjectSharedDir);
}

Error loadSharedUsers(std::vector<std::string> *pUsers)
{
   return core::readStringVectorFromFile(sharedUsersPath(),
            pUsers);
}

Error saveSharedUsers(std::vector<std::string>& users)
{
   return core::writeStringVectorToFile(sharedUsersPath(),
             users);
}

Error getProjectOwner(uid_t* pUid)
{
   // pull the owner from the directory
   struct stat st;
   if (::stat(projects::projectContext().directory().absolutePath().c_str(),
              &st) == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      error.addProperty("path", projects::projectContext().directory());
      return error;
   }
   
   *pUid = st.st_uid;
   return Success();
}

Error getSharedUsers(const json::JsonRpcRequest& request,
                     json::JsonRpcResponse* pResponse)
{
   // if we don't have a record of shared users, just return an empty list
   if (!sharedUsersPath().exists())
   {
      pResponse->setResult(json::Array());
      return Success();
   }

   // find the project owner
   uid_t ownerUid;
   Error error = getProjectOwner(&ownerUid);
   if (error)
      return error;

   // read the list of non-owners with whom the project is shared
   std::vector<std::string> sharedUsers;
   error = loadSharedUsers(&sharedUsers);
   if (error)
      return error;

   json::Array allUsers;

   // if we aren't the owner, show the owner as one of the users with whom the
   // project is shared
   if (ownerUid != ::getuid())
   {
      json::Object owner;
      core::system::user::User user;
      Error error = core::system::user::userFromId(ownerUid, &user);
      if (error)
         return(error);
      owner["username"] = user.username;
      owner["role"] = "owner";
      allUsers.push_back(owner);
   }

   // add the non-owners
   for (unsigned i = 0; i < sharedUsers.size(); i++)
   {
      json::Object collaborator;
      collaborator["username"] = sharedUsers[i];
      collaborator["role"] = "collaborator";
      allUsers.push_back(collaborator);
   }

   pResponse->setResult(allUsers);

   return Success();
}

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

   // write an empty file (we won't fill it until we have permissions set)
   error = writeStringToFile(projectEntry, "");
   if (error)
      return error;

   core::system::user::User currentUser;
   error = userFromId(::getuid(), &currentUser);
   if (error)
      return error;

   // create the data to write into the entryfile
   json::Object entry;
   entry[kProjectEntryDir] =
         projects::projectContext().directory().absolutePath();
   entry[kProjectEntryFile] =
         projects::projectContext().file().absolutePath();
   entry[kProjectEntryOwner] = currentUser.username;
   entry[kProjectEntrySharedWith] = json::toJsonArray(userNames);

   // write the data into the entry file
   std::ofstream entryStream(projectEntry.absolutePath().c_str(),
                             std::ios::out);
   json::write(entry, entryStream);
   entryStream.close();

   return Success();
}

Error getProjectEntryPath(FilePath* pEntryPath)
{
   // ensure we have a place to put the entry file
   FilePath projectEntryDir = sharedProjectsPath();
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
   *pEntryPath = projectEntryDir.complete(
            projectId.asString() + kProjectEntryExt);
   return Success();
}

Error setSharedUsers(const json::JsonRpcRequest& request,
                     json::JsonRpcResponse* pResponse)
{
   json::Array sharedUsers;
   json::Object result;

   Error error = json::readParams(request.params, &sharedUsers);
   if (error)
      return error;

   // read the list of users from JSON
   std::vector<std::string> users;
   json::fillVectorString(sharedUsers, &users);

   // look up user ids for all the users we're about to share with
   std::vector<uid_t> userIds;
   getUidsFromNames(users, &userIds);
   
   // get the project owner's UID 
   uid_t ownerUid;
   error = getProjectOwner(&ownerUid);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // ensure that we have project entry file and shared user files--we don't
   // actually populate these until we've successfully set ACLs, so that in the
   // event of a failure they won't represent an incorrect state, but we need
   // them to exist in some form so they'll get ACL'ed.
   error = sharedUsersPath().ensureFile();
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   FilePath projectEntryPath;
   error = getProjectEntryPath(&projectEntryPath);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // initialize the project entry object if necessary
   if (!projectEntryPath.exists())
   {
      error = projectEntryPath.ensureFile();
      if (error)
         return error;
      error = core::system::changeFileMode(projectEntryPath,
                                   core::system::UserReadWriteMode, false);
      if (error)
         return error;
   }


   // create the request (see header defining constants for an overview of the
   // request structure)

   json::Array objects;

   // request to apply ACL to whole project directory 
   json::Object project;
   project[kAclObjectType] = kAclObjectTypeProject;
   project[kAclObjectPath] = 
      projects::projectContext().directory().absolutePath();
   objects.push_back(project);

   // request to apply ACL to project entry (in shared storage)
   json::Object entry;
   entry[kAclObjectType] = kAclObjectTypeFile;
   entry[kAclObjectPath] = projectEntryPath.absolutePath();
   objects.push_back(entry);

   // add UIDs and objects to request (include project owner) 
   std::vector<int> intUids (userIds.begin(), userIds.end());
   intUids.push_back(static_cast<int>(ownerUid));
   json::Object aclSpec; 
   aclSpec[kAclRequestUid] = static_cast<int>(::getuid());
   aclSpec[kAclUids]       = json::toJsonArray<int>(intUids);
   aclSpec[kAclObjects]    = objects;

   // invoke the RPC
   json::Value aclResult;
   error = server_rpc::invokeServerRpc(kAclEndpoint, aclSpec, &aclResult);

   // check to see if it succeeded
   json::Object aclResultObj = aclResult.get_obj();
   json::Object::iterator it = aclResultObj.find(kAclResultSucceeded);
   if (it != aclResultObj.end() &&
       it->second.type() == json::BooleanType &&
       it->second.get_bool())
   {
      // the ACL change was successful -- update the project entry file and
      // the shared user list
      error = applyProjectEntry(projectEntryPath, userIds, users);
      if (error)
      {
         LOG_ERROR(error);
         return error;
      }

      error = saveSharedUsers(users);
      if (error)
      {
         LOG_ERROR(error);
         return error;
      }
   }

   // we updated the ACL; let other users know (this is primarily to help
   // terminate sessions for users who no longer have access)
   error = distributed_events::emitDistributedProjectEvent(DistributedEvent(
                        DistEvtProjectACLChanged, aclSpec));
   if (error)
      LOG_ERROR(error);

   pResponse->setResult(aclResult);
   return Success();
}

Error getAllUsers(const json::JsonRpcRequest&, json::JsonRpcResponse* pResponse)
{
   std::vector<std::string> users;

   // We need to figure out which users are "real" users and which are
   // system accounts. On some systems this information is supplied in
   // /etc/login.defs, but not all; on systems in which it isn't supplied, guess
   // the nearest multiple of 100 or 1000
   long int minId = ::getuid() - (::getuid() % 100);
   if (minId > 1000)
      minId = minId - (minId % 1000);

   // if /etc/login.defs exists, scan it and look for a UID_MIN setting
   FilePath loginDefs("/etc/login.defs");
   if (loginDefs.exists())
   {
      const char uidMin[] = "UID_MIN";
      std::ifstream defStream(loginDefs.absolutePath().c_str());
      std::string line;
      while (std::getline(defStream, line))
      {
         if (line.substr(0, sizeof(uidMin) - 1) == uidMin)
         {
            long uid = ::strtol(line.substr(sizeof(uidMin) + 1).c_str(),
                               NULL, 10);
            if (uid == 0 || uid == LONG_MAX || uid == LONG_MIN)
            {
               LOG_WARNING_MESSAGE("Could not read UID_MIN value from "
                                   "/etc/login.defs: \n" + line);
            }
            else
            {
               minId = uid;
            }
            break;
         }
      }
   }

   // enumerate the password file and return the list of users
   ::setpwent();
   struct passwd* pPwent = NULL;
   while ((pPwent = ::getpwent()) != NULL)
   {
      // return only users with IDs above UID_MIN, and don't return the current
      // user
      if (pPwent->pw_uid >= minId &&
          pPwent->pw_uid != ::getuid())
         users.push_back(pPwent->pw_name);
   }
   ::endpwent();

   pResponse->setResult(json::toJsonArray(users));
   return Success();
}

bool isSharingConfigValid(std::string* pErrMsg)
{
   // Ensure that the shared storage folder exists
   std::string sharedPath = options().getOverlayOption(kSharedStoragePath);
   if (sharedPath.empty())
   {
      *pErrMsg = "The server is not configured with a shared storage folder; "
            "ask your administrator to set the " kSharedStoragePath " option "
            "to a folder accessible to all RStudio Server users.";
      return false;
   }
   if (!FilePath(sharedPath).exists())
   {
      *pErrMsg = "The shared storage folder " + sharedPath +
            " does not exist.";
      return false;
   }

   return true;
}

Error validateSharingConfig(const json::JsonRpcRequest& ,
                     json::JsonRpcResponse* pResponse)
{
   json::Object result;
   std::string errMsg;
   result["config_valid"] = isSharingConfigValid(&errMsg);
   result["error_message"] = errMsg;
   pResponse->setResult(result);
   return Success();
}

bool writeTimeDescending(const FileInfo &first, const FileInfo& second)
{
   return first.lastWriteTime() > second.lastWriteTime();
}

Error getSharedProjects(const json::JsonRpcRequest& request,
                     json::JsonRpcResponse* pResponse)
{
   // read max number of records to return
   int maxRecords = 0;
   Error error = json::readParams(request.params, &maxRecords);
   if (error)
      return error;

   core::system::FileScannerOptions options;
   options.recursive = false;
   tree<FileInfo> sharedProjectFiles;

   // if the shared projects path doesn't exist, just return an emtpy list
   if (!sharedProjectsPath().exists())
   {
      pResponse->setResult(json::Array());
      return Success();
   }

   // populate file information
   error = core::system::scanFiles(
            core::toFileInfo(sharedProjectsPath()),
            options, &sharedProjectFiles);
   if (error)
      return error;

   // extract current user information
   core::system::user::User currentUser;
   error = userFromId(::getuid(), &currentUser);
   if (error)
      return error;

   // extract all the project entry files
   json::Array result;
   std::vector<FileInfo> projectEntries;
   for (tree<FileInfo>::iterator it = sharedProjectFiles.begin();
        it != sharedProjectFiles.end(); it++)
   {
      FilePath filePath(it->absolutePath());
      if (filePath.extensionLowerCase() != kProjectEntryExt)
         continue;
      projectEntries.push_back(*it);
   }

   // sort them by recency
   std::sort(projectEntries.begin(), projectEntries.end(), writeTimeDescending);

   // accumulate results until we run out of files or until we hit the user-
   // defined maximum
   for (std::vector<FileInfo>::iterator it = projectEntries.begin();
        it != projectEntries.end(); it++)
   {
      // attempt to read the contents from the file--it's fully expected that
      // this will fail for many files since we cannot read project entries that
      // aren't shared with us
      std::string contents;
      error = core::readStringFromFile(FilePath(it->absolutePath()), &contents);
      if (error || contents.empty())
         continue;

      // skip files that don't parse or don't parse to JSON objects
      json::Value entryVal;
      if (!json::parse(contents, &entryVal))
         continue;
      if (entryVal.type() != json::ObjectType)
         continue;
      json::Object entry = entryVal.get_obj();

      // ensure that the project's .Rproj entry is valid if present
      json::Object::iterator fileIt = entry.find(kProjectEntryFile);
      if (fileIt != entry.end() &&
          fileIt->second.type() == json::StringType)
      {
         if (!FilePath(fileIt->second.get_str()).exists())
            continue;
      }

      // validate that we're on the list of users the project is shared with
      // (we should already be on the list since we were able to read the file,
      // so this validation is secondary)
      json::Object::iterator entryIt = entry.find(kProjectEntrySharedWith);
      if (entryIt == entry.end())
         continue;

      // extract the list of shared users
      json::Value arrVal = entryIt->second;
      if (arrVal.type() != json::ArrayType)
         continue;
      json::Array arr = arrVal.get_array();
      for (json::Array::iterator arrIt = arr.begin();
           arrIt != arr.end(); arrIt++)
      {
         if (arrIt->type() != json::StringType)
            continue;
         if (arrIt->get_str() == currentUser.username)
         {
            // we're on the list! save this entry and finish up if we hit a
            // user-specified max
            result.push_back(entry);
            if (maxRecords > 0 &&
                result.size() >= static_cast<unsigned>(maxRecords))
               break;
         }
      }
   }

   pResponse->setResult(result);
   return Success();
}

void onDistributedEvent(const DistributedEvent& event)
{
   if (event.type() == DistEvtProjectACLChanged)
   {
      // read the new list of users who have access to the project
      json::Array uids;
      Error error = json::readObject(event.data(),
                                     kAclUids, &uids);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         // look for our own user ID in the list
         std::vector<int> intUids;
         json::fillVectorInt(uids, &intUids);
         uid_t uid = ::getuid();
         for (unsigned i = 0; i < intUids.size(); i++)
         {
            if (uid == static_cast<uid_t>(intUids[i]))
            {
               // no work to do, we still have access
               return;
            }
         }

         // if we got here, we don't have access any more; let client know
         module_context::enqueClientEvent(
                  ClientEvent(client_events::kProjectAccessRevoked));
      }
   }
}


} // anonymous namespace

Error initialize()
{
   using namespace session::module_context;

   events().onDistributedEvent.connect(onDistributedEvent);

   ExecBlock initBlock;
   initBlock.addFunctions()
      (bind(registerRpcMethod, "get_shared_users", getSharedUsers))
      (bind(registerRpcMethod, "get_all_users", getAllUsers))
      (bind(registerRpcMethod, "set_shared_users", setSharedUsers))
      (bind(registerRpcMethod, "get_shared_projects", getSharedProjects))
      (bind(registerRpcMethod, "validate_sharing_config",
            validateSharingConfig));

   return initBlock.execute();
}

} // namespace project_sharing
} // namespace modules
} // namespace session
} // namespace rstudio
