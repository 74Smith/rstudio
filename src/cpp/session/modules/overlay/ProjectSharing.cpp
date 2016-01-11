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

#include <boost/make_shared.hpp>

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
#include <session/SessionWorkspaces.hpp>
#include <session/projects/SessionProjects.hpp>
#include <session/projects/SessionProjectSharing.hpp>
#include <session/SessionClientEvent.hpp>

#include <acls/AclsConstants.hpp>

#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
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
   return session::workspaces::getSharedProjectsPath(
         FilePath(options().getOverlayOption(kSharedStoragePath)));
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
   aclSpec[kAclOperation]  = kAclOpApplyAcl;
   aclSpec[kAclRequestUid] = static_cast<int>(::getuid());
   aclSpec[kAclUids]       = json::toJsonArray<int>(intUids);
   aclSpec[kAclObjects]    = objects;

   // invoke the RPC

   // TODO: There are actually two ways that the aclResult returned might
   // not be an object (and thus throw an exception when aclResult.get_obj
   // is called):
   //
   //  - The aclRequestHandler returns a json boolean when it can't find
   //    the ACL request helper binary
   //  - invokeServerRpc returns a json NULL when there is no response
   //    body returned from a call
   //
   // We need to either ensure more uniform return values or handle the
   // null case within the calls
   //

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


// Class which provides access to information on a posix group
// when reading group information from the system we need to
// provide a buffer where the data structure is copied into. This
// noncopyable class manages both the group info structure
// obtained from the system as well as the correponding buffer.
class GroupInfo : boost::noncopyable
{
public:
   static Error create(const std::string& groupName,
                       boost::shared_ptr<GroupInfo>* ppGroupInfo)
   {
      // allocate group info shared_ptr
      using namespace boost;
      shared_ptr<GroupInfo> pGroupInfo = make_shared<GroupInfo>();

      // declare pointers passed to the system
      struct group* ptrGrp = &(pGroupInfo->grp_);
      struct group* tempPtrGrp ;

      // get the estimated size of the groups data
      int buffSize = ::sysconf(_SC_GETGR_R_SIZE_MAX);
      if (buffSize == -1)
         buffSize = 4096; // some systems return -1, be conservative!

      // call until we pass a buffer large enough for the data
      int result = 0;
      do
      {
         // double the size of the suggested/previous buffer
         buffSize *= 2;
         pGroupInfo->buffer_.reserve(buffSize);

         // attempt the read
         result = ::getgrnam_r(groupName.c_str(),
                               ptrGrp,
                               &(pGroupInfo->buffer_[0]),
                               buffSize,
                               &tempPtrGrp);

      } while (result == ERANGE);

      // check for no group data
      if (tempPtrGrp == NULL)
      {
         if (result == 0) // will happen if group is simply not found
            result = EACCES;
         Error error = systemError(result, ERROR_LOCATION);
         error.addProperty("group-name", groupName);
         return error;
      }
      else
      {
         *ppGroupInfo = pGroupInfo;
         return Success();
      }
   }

   GroupInfo() {}

   char* name() { return grp_.gr_name; }
   char* pwd() { return grp_.gr_passwd; }
   gid_t gid() { return grp_.gr_gid; }
   char** mem() { return grp_.gr_mem; }

private:
   struct group grp_;
   std::vector<char> buffer_;
};


Error getAllUsers(const json::JsonRpcRequest&, json::JsonRpcResponse* pResponse)
{
   std::vector<std::string> users;

   // get the group definitions for any groups which are required
   using namespace boost ;
   std::vector<shared_ptr<GroupInfo> > groups;
   char_separator<char> comma(",");
   tokenizer<char_separator<char> > groupNames(options().authRequiredUserGroup(),
                                               comma);
   BOOST_FOREACH(std::string groupName, groupNames)
   {
      boost::algorithm::trim(groupName);
      boost::shared_ptr<GroupInfo> pGroupInfo;
      Error error = GroupInfo::create(groupName, &pGroupInfo);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }
      groups.push_back(pGroupInfo);
   }

   // enumerate the password file and return the list of users
   // that pass our various filters
   ::setpwent();
   struct passwd* pPwent = NULL;
   while ((pPwent = ::getpwent()) != NULL)
   {
      // don't return the current user
      if (pPwent->pw_uid == core::system::effectiveUserId())
         continue;

      // don't return users with id below the minimum
      if (pPwent->pw_uid < options().authMinimumUserId())
         continue;

      // don't return the "nobody" user
      std::string username(pPwent->pw_name);
      if (username == "nobody")
         continue;

      // ensure that the user belongs to one of the required groups
      bool meetsGroupRequirement = false;
      if (!groups.empty())
      {
         BOOST_FOREACH(shared_ptr<GroupInfo> pGrp, groups)
         {
            // see if the group id matches the user's group id
            if (pGrp->gid() == pPwent->pw_gid)
            {
               meetsGroupRequirement = true;
               break;
            }

            // scan the list of member names for this user
            char** pUsers = pGrp->mem();
            while (*pUsers)
            {
               const char* pUser = *(pUsers++);
               if (username.compare(pUser) == 0)
               {
                  meetsGroupRequirement = true;
                  break;
               }
            }
         }
      }
      else
      {
         meetsGroupRequirement = true;
      }

      // add if we met the group requirement
      if (meetsGroupRequirement)
         users.push_back(pPwent->pw_name);
   }
   ::endpwent();

   // return list of users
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

Error getSharedProjects(const json::JsonRpcRequest& request,
                     json::JsonRpcResponse* pResponse)
{
   // read max number of records to return
   int maxRecords = 0;
   Error error = json::readParams(request.params, &maxRecords);
   if (error)
      return error;

   json::Array result;
   error = session::workspaces::getSharedProjects(
       maxRecords,
       session::options().userScratchPath(),
       FilePath(session::options().getOverlayOption(kSharedStoragePath)),
       &result);
   if (error)
      return error;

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

// When file permission bits are changed, it has the side effect of wiping the
// file's ACL mask, so that the ACL (while present) isn't applied; here, we
// request that the ACL mask is recomputed.
void onPermissionsChanged(const core::FilePath file)
{
   // create the ACL modification spec
   json::Object entry;
   entry[kAclObjectType] = kAclObjectTypeFile;
   entry[kAclObjectPath] = file.absolutePath();
   json::Array objects;
   objects.push_back(entry);

   json::Object aclSpec; 
   aclSpec[kAclOperation]  = kAclOpResetMask;
   aclSpec[kAclRequestUid] = static_cast<int>(::getuid());
   aclSpec[kAclObjects]    = objects;

   // TODO: see comment above on line 327 regarding the various types
   // of return value possible in aclResult and apply the same fix here

   // invoke the RPC
   json::Value aclResult;
   Error error = server_rpc::invokeServerRpc(kAclEndpoint, aclSpec, 
                                             &aclResult);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // check to see whether it succeeded
   bool succeeded = false;
   error = json::readObject(aclResult.get_obj(), kAclResultSucceeded, 
         &succeeded);
   if (error)
   {
      LOG_ERROR(error);
   }
   else if (!succeeded) 
   {
      LOG_WARNING_MESSAGE("Failed to reset ACL permission mask on " + 
            file.absolutePath());
   }
}


} // anonymous namespace

Error initialize()
{
   using namespace session::module_context;

   events().onDistributedEvent.connect(onDistributedEvent);
   events().onPermissionsChanged.connect(onPermissionsChanged);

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
