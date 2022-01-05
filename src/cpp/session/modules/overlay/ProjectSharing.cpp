/*
 * ProjectSharing.cpp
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

#include <fstream>

#include <boost/make_shared.hpp>

#include <shared_core/Error.hpp>
#include <core/Exec.hpp>
#include <core/FileSerializer.hpp>
#include <core/collection/Tree.hpp>
#include <core/SocketRpc.hpp>

#include <core/system/FileScanner.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/PosixGroup.hpp>

#include <core/http/LocalStreamBlockingClient.hpp>
#include <core/http/URL.hpp>

#include <session/SessionServerRpc.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/SessionScopes.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionWorkspaces.hpp>
#include <session/projects/SessionProjects.hpp>
#include <session/projects/SessionProjectSharing.hpp>
#include <session/SessionClientEvent.hpp>
#include <session/SessionDistributedEvents.hpp>

#include <acls/AclsConstants.hpp>

#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <stdio.h>

#include "ProjectSharing.hpp"
#include "ProjectEntry.hpp"
#include "ProjectUsers.hpp"

#define SHARING_SETTINGS_FILE "project-user-list"

#define kProjectAccessRevokedSetting "project-access-revoked"

#define kAllUsersEndpoint "/all-users"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_sharing {
namespace {

std::string s_aclSharedSecret;

static bool s_accessRevoked = false;

/**
 * Creates a spec for an ACL change operation; returns a JSON object with
 * common (provider) fields filled out.
 */
json::Object createAclSpec()
{
   json::Object aclSpec;
   aclSpec[kAclVersion]       = options().getOverlayOption(kNfsAclVersion);
   aclSpec[kAclPrincipalType] = options().getOverlayOption(kNfs4PrincipalType);
   aclSpec[kAclDomain]        = options().getOverlayOption(kNfs4Domain);
   return aclSpec;
}

void getUidsFromNames(const std::vector<std::string>& users,
                      std::vector<uid_t> *pUids)
{
   for (unsigned i = 0; i < users.size(); i++)
   {
      core::system::User user;
      Error error = core::system::User::getUserFromIdentifier(users[i], user);
      if (error)
         LOG_ERROR(error);
      else
         pUids->push_back(user.getUserId());
   }
}

FilePath sharedUsersPath()
{
   return projects::projectContext().sharedScratchPath().completePath(
            SHARING_SETTINGS_FILE);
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
   if (::stat(projects::projectContext().directory().getAbsolutePath().c_str(),
              &st) == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      error.addProperty("path", projects::projectContext().directory());
      return error;
   }
   
   *pUid = st.st_uid;
   return Success();
}

Error getUsersFromRequiredGroups(std::vector<std::string>* pOutUsers, const std::string& filterUser = "")
{
   using namespace boost;

   if (options().authRequiredUserGroup().empty())
      return Success();

   Error returnError;

   // enumerate all of the users in the specified required groups
   std::string requiredGroups = options().authRequiredUserGroup();
   char_separator<char> comma(",");
   tokenizer<char_separator<char> > groupNames(requiredGroups, comma);
   BOOST_FOREACH(std::string groupName, groupNames)
   {
      boost::algorithm::trim(groupName);
      core::system::group::Group group;
      Error error = core::system::group::groupFromName(groupName, &group);
      if (error)
      {
         LOG_ERROR(error);
         returnError = error; // we only return the last error
         continue;
      }
      BOOST_FOREACH(std::string userName, group.members)
      {
         // skip if we already have this user
         if (std::find(pOutUsers->begin(), pOutUsers->end(), userName) != pOutUsers->end())
            continue;

         // skip if this is the specified filter user
         if (!filterUser.empty() && userName == filterUser)
            continue;

         pOutUsers->push_back(userName);
      }
   }

   // return last error to occur (if any)
   return returnError;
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

   // get the set of users in required groups (if specified)
   std::vector<std::string> users;
   Error groupError;
   if (options().getBoolOverlayOption(kProjectSharingEnumerateServerUsers))
      groupError = getUsersFromRequiredGroups(&users);
   std::set<std::string> authUsers(users.begin(), users.end());

   // if we aren't the owner, show the owner as one of the users with whom the
   // project is shared
   if (ownerUid != ::geteuid())
   {
      json::Object owner;
      core::system::User user;
      Error error = core::system::User::getUserFromIdentifier(ownerUid, user);
      if (error)
         return(error);
      owner["username"] = user.getUsername();
      owner["role"] = "owner";

      allUsers.push_back(owner);
   }

   // add the non-owners
   for (unsigned i = 0; i < sharedUsers.size(); i++)
   {
      const std::string& username = sharedUsers[i];

      // filter out user if it does not belong to required groups (if specified)
      // we only do the filtering if the call to get users from groups was successful
      // otherwise, errors could prevent legitimate users from being displayed
      // we also only check the required groups if the legacy (non-db) scan setting is enabled
      if (options().getBoolOverlayOption(kProjectSharingEnumerateServerUsers) &&
          !options().authRequiredUserGroup().empty() &&
          authUsers.find(username) == authUsers.end() &&
          !groupError)
      {
         continue;
      }

      json::Object collaborator;
      collaborator["username"] = username;
      collaborator["role"] = "collaborator";
      allUsers.push_back(collaborator);
   }

   pResponse->setResult(allUsers);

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
   sharedUsers.toVectorString(users);
   std::sort(users.begin(), users.end());

   // look up user ids for all the users we're about to share with
   // we only do this for non-launcher sessions as it is likely that
   // a launcher session will not have the user IDs present as it is running
   // in a locked down environment (such as a container) - rserver will have to do this translation
   std::vector<uid_t> userIds;
   if (!options().getBoolOverlayOption(kLauncherSessionOption))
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

   // an attempt to share the project indicates that we should be using user-
   // specific .RData and .Rhistory files so create the .Ruserdata directory
   if (users.size() > 0) 
   {
      FilePath projectDir = projects::projectContext().directory();
      FilePath userdataDir = projectDir.completeChildPath(".Ruserdata");
      error = userdataDir.ensureDirectory();
      if (error)
         LOG_ERROR(error);
   }

   // ensure we have a project entry file
   FilePath projectEntryPath;
   error = ensureProjectEntryPath(&projectEntryPath);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // create the request (see header defining constants for an overview of the
   // request structure)
   json::Array objects;

   // request to apply ACL to whole project directory 
   json::Object project;
   project[kAclObjectType] = kAclObjectTypeProject;
   project[kAclObjectPath] = 
      projects::projectContext().directory().getAbsolutePath();
   objects.push_back(project);

   // request to apply ACL to project entry (in shared storage)
   json::Object entry;
   entry[kAclObjectType] = kAclObjectTypeFile;
   entry[kAclObjectPath] = projectEntryPath.getAbsolutePath();
   objects.push_back(entry);

   // add UIDs and objects to request (include project owner) 
   std::vector<int> intUids (userIds.begin(), userIds.end());
   intUids.push_back(static_cast<int>(ownerUid));
   json::Object aclSpec = createAclSpec(); 
   aclSpec[kAclOperation]  = kAclOpApplyAcl;
   aclSpec[kAclRequestUid] = static_cast<int>(::geteuid());
   aclSpec[kAclUids]       = json::toJsonArray<int>(intUids);
   aclSpec[kAclObjects]    = objects;

   // when in a launcher session, it's possible we are running in a container
   // where no UIDs (other than our own) are visible - in this case, we will
   // have to rely on the rserver service to handle the translation of usernames
   // to user ids
   if (options().getBoolOverlayOption(kLauncherSessionOption))
   {
      aclSpec[kAclUsernames] = json::toJsonArray<std::string>(users);
   }

   // invoke the RPC
   json::Value aclResult;
   Error aclError = server_rpc::invokeServerRpc(kAclEndpoint, aclSpec, &aclResult);
   if (aclError)
   {
      LOG_ERROR(aclError);
   }
   else
   {
      // if an object was returned, continue processing (if the RPC fails
      // or doesn't come back with a valid object we rely on other logging to
      // produce a diagnostic message)
      bool succeeded = false;
      if (aclResult.isObject())
      {
         error = json::readObject(aclResult.getObject(), kAclResultSucceeded, succeeded);
         if (error)
         {
            LOG_ERROR(error);
         }
      }
      if (succeeded)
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
   }

   // we updated the ACL; let other users know (this is primarily to help
   // terminate sessions for users who no longer have access)
   error = emitDistributedProjectEvent(DistributedEvent(DistEvtProjectACLChanged,
                                                        aclSpec,
                                                        module_context::activeSession().id()));
   if (error)
      LOG_ERROR(error);

   // if an error occurred while applying the ACL spec, return that to the user
   if (aclError)
   {
      return aclError;
   }

   pResponse->setResult(aclResult);
   return Success();
}

Error getAllUsers(const json::JsonRpcRequest&, json::JsonRpcResponse* pResponse)
{
   std::vector<std::string> users;

   // extract current user
   core::system::User self;
   Error error = core::system::User::getCurrentUser(self);
   if (error)
      return error;

   if (!options().getBoolOverlayOption(kProjectSharingEnumerateServerUsers))
   {
      // get available users from the RStudio auth database via RPC
      json::Value result;
      error = server_rpc::invokeServerRpc(kAllUsersEndpoint, json::Object(), &result);
      if (error)
      {
         // log the error to make it visible to the admin (very likely the result of a misconfigured
         // callback address)
         LOG_ERROR(error);

         // return the error to the client
         return error;
      }
      else
      {
         if (result.isObject())
         {
            json::Array res;
            error = json::readObject(result.getObject(), "result", res);
            if (error)
            {
               LOG_ERROR(error);
            }
            else
            {
               for (const auto& userVal : res)
               {
                  if (userVal.isObject())
                  {
                     std::string username;
                     error = json::readObject(userVal.getObject(), "username", username);
                     if (error)
                     {
                        LOG_ERROR(error);
                     }
                     else
                     {
                        // do not count ourselves as a user that can be shared with
                        if (!username.empty() && username != self.getUsername())
                           users.push_back(username);
                     }
                  }
               }
            }
         }
         else
         {
            LOG_ERROR_MESSAGE("Received invalid RPC response when getting all RStudio users: " +
                              result.write());
         }
      }
   }
   else if (!options().authRequiredUserGroup().empty())
   {
      // if required user groups are present, build the list of users by
      // enumerating those groups specifically rather than the entire list of
      // users. in addition to being more efficient, this allows customers to
      // use LDAP providers with user enumeration disabled (some providers such
      // as sssd disable enumeration of the full user list by default)
      getUsersFromRequiredGroups(&users, self.getUsername());
   }
   else
   {
      // there aren't any required groups, so we just need to return the entire
      // user list, minus system users and ourselves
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

         users.push_back(pPwent->pw_name);
      }
      ::endpwent();
   }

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
       session::options().userHomePath(),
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
      Error error = json::readObject(event.data(), kAclUids, uids);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         // look for our own user ID in the list
         std::vector<int> intUids;
         uids.toVectorInt(intUids);
         uid_t uid = ::geteuid();
         for (unsigned i = 0; i < intUids.size(); i++)
         {
            if (uid == static_cast<uid_t>(intUids[i]))
            {
               // no work to do, we still have access
               return;
            }
         }

         // if we got here, we don't have access any more; let client know
         s_accessRevoked = true;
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
   // There's no point in doing this if the project isn't shared, and it will
   // generate spurious warnings on systems not compatible with project sharing
   if (!sharedUsersPath().exists())
   {
      return;
   }

   // Ensure the project is shared with at least 1 other user
   std::vector<std::string> sharedUsers;
   Error error = loadSharedUsers(&sharedUsers);
   if (error)
   {
      // For safety, if we can't read the list, log the error and reset permissions
      LOG_ERROR(error);
   }
   else if (sharedUsers.empty())
   {
      // The project isn't shared with anyone else, no need to reset permissions
      return;
   }

   // create the ACL modification spec
   json::Object entry;
   entry[kAclObjectType] = kAclObjectTypeFile;
   entry[kAclObjectPath] = file.getAbsolutePath();
   json::Array objects;
   objects.push_back(entry);

   json::Object aclSpec = createAclSpec(); 
   aclSpec[kAclOperation]     = kAclOpResetMask;
   aclSpec[kAclRequestUid]    = static_cast<int>(::geteuid());
   aclSpec[kAclObjects]       = objects;

   // invoke the RPC; do this asynchronously since this is a best effort operation
   json::Value aclResult;
   server_rpc::invokeServerRpcAsync(kAclEndpoint, aclSpec,
      [file](const json::Value& aclResult)
      {
         // check to see whether it succeeded
         bool succeeded = false;
         if (aclResult.isObject())
         {
            Error error = json::readObject(aclResult.getObject(), kAclResultSucceeded, succeeded);
            if (error)
            {
               LOG_ERROR(error);
            }
         }

         if (!succeeded)
         {
            LOG_WARNING_MESSAGE("Failed to reset ACL permission mask on " + 
                  file.getAbsolutePath());
         }
      },
      [](const Error& error)
      {
         LOG_ERROR(error);
      });
}

void onClientInit()
{
   // check to see if we have a pending access revocation
   // if so, we need to deliver another event to the client
   // as they missed the last one that we delivered
   if (s_accessRevoked)
   {
      module_context::enqueClientEvent(
               ClientEvent(client_events::kProjectAccessRevoked));
   }
}

void onSuspend(Settings*)
{
   // save whether or not access to this project has been revoked
   FilePath suspendedSessionData = module_context::sessionScratchPath().completePath("suspended-session-data");
   if (!suspendedSessionData.exists())
      return;

   FilePath settingsPath = suspendedSessionData.completePath("settings");
   Settings settings;
   settings.initialize(settingsPath);
   settings.set(kProjectAccessRevokedSetting, s_accessRevoked);
}

void onResume(const Settings&)
{
   FilePath suspendedSessionData = module_context::sessionScratchPath().completePath("suspended-session-data");
   if (!suspendedSessionData.exists())
      return;

   FilePath settingsPath = suspendedSessionData.completePath("settings");
   if (!settingsPath.exists())
      return;

   Settings settings;
   settings.initialize(settingsPath);

   // if we are restoring and access has been revoked
   // we need to restore our internal tracking flag
   if (settings.getBool(kProjectAccessRevokedSetting))
   {
      s_accessRevoked = true;
   }
}

} // anonymous namespace

Error initialize()
{
   using namespace session::module_context;

   // nor is it useful if project sharing is disabled
   if (!options().projectSharingEnabled())
      return Success();

   events().onClientInit.connect(onClientInit);
   events().onDistributedEvent.connect(onDistributedEvent);
   events().onPermissionsChanged.connect(onPermissionsChanged);

   addSuspendHandler(SuspendHandler(boost::bind(onSuspend, _2), onResume));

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
