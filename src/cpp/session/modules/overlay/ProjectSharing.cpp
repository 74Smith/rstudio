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

#include <acls/AclsConstants.hpp>

#include <sys/acl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <pwd.h>
#include <stdio.h>

#include "ProjectSharing.hpp"

#define SHARING_SETTINGS_FILE "project-sharing.users"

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

Error addUidPerms(acl_perm_t userPerm, uid_t uid, acl_t* pAcl)
{
   // create a new entry
   acl_entry_t entry = { 0 };
   if (::acl_create_entry(pAcl, &entry) != 0)
      return systemError(errno, ERROR_LOCATION);

   // apply the user ID
   if (::acl_set_tag_type(entry, ACL_USER) != 0)
      return systemError(errno, ERROR_LOCATION);
   if (::acl_set_qualifier(entry, &uid) != 0)
      return systemError(errno, ERROR_LOCATION);

   // get the entry's existing permission set
   acl_permset_t perms = { 0 };
   if (::acl_get_permset(entry, &perms) != 0)
      return systemError(errno, ERROR_LOCATION);

   // clear it and set the new permissions
   if (::acl_add_perm(perms, userPerm))
      return systemError(errno, ERROR_LOCATION);

   return Success();
}

Error createAcl(acl_perm_t userPerm, const std::vector<uid_t>& users,
                bool includeSelf, acl_t* pAcl)
{
   // create ACL entries for each user
   Error error;
   for (unsigned i = 0; i < users.size(); i++)
   {
      error = addUidPerms(userPerm, users[i], pAcl);
      if (error)
         return error;
   }

   // add an entry for ourselves if requested (used when creating default
   // directory ACLs)
   if (includeSelf)
   {
      error = addUidPerms(userPerm, ::getuid(), pAcl);
      if (error)
         return error;
   }

   // calculate the new ACL's mask
   if (::acl_calc_mask(pAcl) != 0)
      return systemError(errno, ERROR_LOCATION);

   return Success();
}

Error applyAcl(const char* filePath,
               bool isDirectory,
               const std::vector<uid_t>& users)
{
   // get the mode of the file
   struct stat st;
   if (::stat(filePath, &st) == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      error.addProperty("path", filePath);
      return error;
   }

   // derive ACL permission bits from user permission bits
   acl_perm_t userPerm = 0;
   if (st.st_mode & S_IRUSR)
      userPerm |= ACL_READ;
   if (st.st_mode & S_IWUSR)
      userPerm |= ACL_WRITE;
   if (st.st_mode & S_IXUSR)
      userPerm |= ACL_EXECUTE;

   // pull the file's existing ACL for modification
   acl_t acl = { 0 };
   acl = ::acl_get_file(filePath, ACL_TYPE_ACCESS);
   if (acl == NULL)
      return systemError(errno, ERROR_LOCATION);

   // clean out all the existing ACL_USER entries
   acl_entry_t entry = { 0 };
   int ok = ::acl_get_entry(acl, ACL_FIRST_ENTRY, &entry);
   while (ok == 1)
   {
      acl_tag_t entryTag;
      if (::acl_get_tag_type(entry, &entryTag) == 0 &&
          entryTag == ACL_USER)
      {
         // it's OK if this fails (it may be an ACL entry not managed by this
         // feature)
         ::acl_delete_entry(acl, entry);
      }
      ok = ::acl_get_entry(acl, ACL_NEXT_ENTRY, &entry);
   }

   // add new ACL_USER entries for each user with permissions
   Error error = createAcl(userPerm, users, isDirectory, &acl);

   // apply the ACL
   if (!error &&
       ::acl_set_file(filePath, ACL_TYPE_ACCESS, acl) != 0)
      error = systemError(errno, ERROR_LOCATION);

   // if this is a directory, make this ACL the default for objects in the
   // directory as well
   if (!error &&
       isDirectory &&
       ::acl_set_file(filePath, ACL_TYPE_DEFAULT, acl) != 0)
      error = systemError(errno, ERROR_LOCATION);

   // clean up
   ::acl_free(acl);

   return error;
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
   Error error = projectEntry.removeIfExists();
   if (error)
      return error;

   // if no users are present, we're done now
   if (userNames.empty())
      return Success();

   // write an empty file (we won't fill it until we have permissions set)
   error = writeStringToFile(projectEntry, "");
   if (error)
      return error;

   // make the file readable only by us and by the users we've shared with
   error = core::system::changeFileMode(projectEntry,
                                core::system::UserReadWriteMode, false);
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
            module_context::activeSession().project());

   // figure out where we should put this entry
   *pEntryPath = projectEntryDir.complete(
            projectId.asString() + kProjectEntryExt);
   return Success();
}

Error publishProjectEntry(const std::vector<uid_t>& users,
                          const std::vector<std::string>& userNames, 
                          const FilePath& entryPath)
{

   // emit the contents into the file
   return applyProjectEntry(entryPath, users, userNames);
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
      return error;

   // ensure that we have project entry file and shared user files--we don't
   // actually populate these until we've successfully set ACLs, so that in the
   // event of a failure they won't represent an incorrect state, but we need
   // them to exist in some form so they'll get ACL'ed.
   error = sharedUsersPath().ensureFile();
   if (error)
      return error;

   FilePath projectEntryPath;
   error = getProjectEntryPath(&projectEntryPath);
   if (error)
      return error;
   error = projectEntryPath.ensureFile();
   if (error)
      return error;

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

   // output request to string
   std::ostringstream oss;
   json::write(aclSpec, oss);

   // form the request 
   core::http::Request req;
   req.setMethod("POST");
   req.setUri(kAclEndpoint);
   req.setHeader("Connection", "close");
   req.setHeader(kAclSharedSecretHeader, s_aclSharedSecret);
   req.setBody(oss.str());

   // send the request to the ACL helper
   core::http::Response resp;
   core::http::sendRequest(FilePath(kAclSocketPath), req, &resp);

   // parse the result
   json::Value aclResult;
   if (!json::parse(resp.body(), &aclResult) ||
       aclResult.type() != json::ObjectType)
   {
      LOG_WARNING_MESSAGE("Received unparseable result from ACL helper: \n" +
            resp.body());
      return Error(json::errc::ParseError, ERROR_LOCATION);
   }

   // check to see if it succeeded
   json::Object aclResultObj = aclResult.get_obj();
   json::Object::iterator it = aclResultObj.find(kAclResultSucceeded);
   if (it != aclResultObj.end() &&
       it->second.type() == json::BooleanType &&
       it->second.get_bool())
   {
      // the ACL change was successful -- update the project entry file and
      // the shared user list
      error = publishProjectEntry(userIds, users, projectEntryPath);
      if (error)
         return error;

      error = saveSharedUsers(users);
      if (error)
         return error;
   }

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
            int uid = ::strtol(line.substr(sizeof(uidMin) + 1).c_str(),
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
   // check that ACLs are supported--this requires that the filesystem on
   // which the project lives is mounted with extended attributes and ACL
   // support, but detecting this state is not trivial, so just attempt to
   // set an ACL and see if it's successful
   FilePath dummyAclFile = module_context::scopedScratchPath().complete(
            "dummy-acl");
   dummyAclFile.removeIfExists();
   Error error = writeStringToFile(dummyAclFile, "");
   if (error)
   {
      *pErrMsg = "Could not create test ACL file: " + error.summary();
      dummyAclFile.removeIfExists();
      return false;
   }

   error = applyAcl(dummyAclFile.absolutePath().c_str(), false,
                    std::vector<uid_t>());
   dummyAclFile.removeIfExists();
   if (error)
   {
      *pErrMsg = "The file system does not appear to support access control "
            "lists (ACLs).\n\n" + error.summary();
      return false;
   }

   // finally, ensure that the shared storage folder exists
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

      // validate that we're on the list of users the project is shared with
      // (we should already be on the list since we were able to read the file,
      // so this validation is secondary)
      json::Object entry = entryVal.get_obj();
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


} // anonymous namespace

Error initialize()
{
   using namespace session::module_context;

   // extract shared secret 
   s_aclSharedSecret = core::system::getenv(kAclSharedSecretEnvVar);
   core::system::unsetenv(kAclSharedSecretEnvVar);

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
