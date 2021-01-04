/*
 * AclsMain.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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


#include <iostream>
#include <stdio.h>
#include <pwd.h>

#include <boost/algorithm/string.hpp>
#include <boost/foreach.hpp>

#include <sys/acl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/capability.h>

#include <core/CrashHandler.hpp>
#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <core/system/PosixSystem.hpp>
#include <shared_core/SafeConvert.hpp>
#include <shared_core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RUserData.hpp>

#include <core/collection/Tree.hpp>

#include <core/system/FileScanner.hpp>
#include <core/system/PosixUser.hpp>

#include <acls/AclsConstants.hpp>

// use the generic provider interface
#include "AclProvider.hpp"

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace acls {

Error dropCaps()
{
   // CAP_FOWNER -- allows us to set ACLs on arbitrary files (so we can share
   // all content in the project)
   //
   // CAP_DAC_READ_SEARCH -- allows us to read arbitrary files/dirs (so we can
   // aggregate permissions when fixing execute bits)
   //
   cap_value_t needed[] = { CAP_FOWNER, CAP_DAC_READ_SEARCH };
   const int numCaps = sizeof(needed) / sizeof(needed[0]);
   cap_t caps;

   // get the initial set of capabilities
   caps = ::cap_get_proc();
   if (caps == NULL) 
      return systemError(errno, ERROR_LOCATION);

   // check to see that we are permitted to acquire each of these
   // capabilities. if we aren't (e.g. server not running as root) don't try;
   // some operations may fail, but most will succeed since most ACL
   // manipulation occurs on a user's own files.
   for (int i = 0; i < numCaps; i++) 
   {
      cap_flag_value_t val;
      if (::cap_get_flag(caps, needed[i], CAP_PERMITTED, &val))
         return systemError(errno, ERROR_LOCATION);
      if (val != CAP_SET) 
         return Success();
   }
   
   // clear the capability set to remove all capabilities we don't need
   if (::cap_clear(caps))
      return systemError(errno, ERROR_LOCATION);

   // set up the capability we need
   if (::cap_set_flag(caps, CAP_EFFECTIVE, numCaps, needed, CAP_SET))
      return systemError(errno, ERROR_LOCATION);
   if (::cap_set_flag(caps, CAP_PERMITTED, numCaps, needed, CAP_SET))
      return systemError(errno, ERROR_LOCATION);

   // apply the new set of capabilities
   if (::cap_set_proc(caps))
      return systemError(errno, ERROR_LOCATION);

   return Success();
}

Error addUidPerms(const std::vector<AclPermission>& permissions, uid_t uid, 
      Acl* pAcl)
{
   boost::shared_ptr<AclEntry> pAclEntry;
   Error error = pAcl->createEntry(uid, &pAclEntry);
   if (error)
      return error;

   BOOST_FOREACH(const AclPermission& permission, permissions)
   {
      pAclEntry->addPermission(permission);
   }

   return Success();
}

Error addUidPerms(AclPermission permission, uid_t uid, Acl* pAcl)
{
   std::vector<AclPermission> permissions;
   permissions.push_back(permission);
   return addUidPerms(permissions, uid, pAcl);
}

Error createAcl(const std::vector<AclPermission>& userPerm, 
      const std::vector<uid_t>& users, uid_t excludeUid, Acl* pAcl)
{
   // create ACL entries for each user
   Error error;
   for (unsigned i = 0; i < users.size(); i++)
   {
      if (users[i] != excludeUid)
      {
         error = addUidPerms(userPerm, users[i], pAcl);
         if (error)
            return error;
      }
   }

   return Success();
}


// This routine ensures that users who are in a project's ACL list are able
// to switch to its directory, by recomputing the ACLs on each of its parent
// directories (up to the owner's home directory). For instance, suppose 
// the following hierarchy exists:
//
// ~bob
// + finance
//   + projections (shared with alice)
//   + current (shared with eve)
// + other
//   + stats (shared with tim)
//
// In this case, execute (--x) rights are necessary as follows:
// ~bob/finance - alice, eve
// ~bob/other - tim
// ~bob - alice, eve, tim
//
// So, for example, if bob shares "projections" with frank, frank now needs
// --x rights on ~bob and ~bob/finance; if bob unshares "current" with eve,
// eve's --x rights must be removed on those same two folders. 

Error fixParentAcls(const AclProvider& provider, const FilePath& projectPath, const FilePath& sharingRootDir)
{
   // get the project owner 
   struct stat st;
   if (::stat(projectPath.getAbsolutePath().c_str(), &st) == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      error.addProperty("path", projectPath);
      return error;
   }

   // find the owner's home directory
   core::system::User owner;
   Error error = core::system::User::getUserFromIdentifier(st.st_uid, owner);
   if (error)
      return error;

   // if no home directory, or the project path isn't inside home or sharing root
   // directories, we have no reference point for fixing ACLs, so do no work 
   FilePath homeDir(owner.getHomePath());
   bool projectInHomeDir = !homeDir.isEmpty() && homeDir.exists() && projectPath.isWithin(homeDir);
   bool projectInRootDir = !sharingRootDir.isEmpty() && sharingRootDir.exists() && projectPath.isWithin(sharingRootDir);
   if (!projectInHomeDir && !projectInRootDir)
   {
      LOG_WARNING_MESSAGE("The project directory " +
                          projectPath.getAbsolutePath() + 
                          " is not inside of the owner's home directory at " +
                          homeDir.getAbsolutePath());

      // if the sharing root dir exists log that project is not part of it
      // if the sharing root dir does not exist we caught that on startup
      if (sharingRootDir.exists())
      {
         LOG_WARNING_MESSAGE("The project directory " +
                             projectPath.getAbsolutePath() + 
                             " is not inside of the shared project root at " + 
                             sharingRootDir.getAbsolutePath());
      }
      return Success();
   }

   // walk up the hierarchy; we'll end at the "top" directory
   FilePath topDir = projectInRootDir ? sharingRootDir : homeDir;
   FilePath currentDir = projectPath;
   do
   {
      // move up one dir (halt if we somehow got somewhere nonsensical)
      currentDir = currentDir.getParent();
      if (currentDir.isEmpty() || !currentDir.exists() ||
          currentDir.getAbsolutePath() == "/")
         break;

      // get all the sub-directories beneath this directory
      core::system::FileScannerOptions options;
      options.recursive = false;
      tree<FileInfo> subDirs;
      Error error = core::system::scanFiles(core::toFileInfo(currentDir),
               options, &subDirs);
      if (error)
      {
         error.addProperty("description", "Could not scan subdirectories of " + 
               currentDir.getAbsolutePath());
         return error;
      }

      // walk through each sub-dir and read the ACLs to discover the set of 
      // users who need access
      std::set<uid_t> subUsers;
      for (tree<FileInfo>::iterator it = subDirs.begin();
           it != subDirs.end(); it++)
      {
         // skip "top" directory itself, and the directory we're walking
         if (it->absolutePath() == topDir.getAbsolutePath() ||
             it->absolutePath() == currentDir.getAbsolutePath())
            continue;

         boost::shared_ptr<Acl> pAcl;
         provider.getAcl(FilePath(it->absolutePath()), &pAcl);
         if (!pAcl)
         {
            // at one point we considered this a fatal error, but we now
            // ignore it; in the wild it's possible for some subdirectories
            // to not support ACLs (e.g. symlinks to non ACL'able objects)
            // while others do. since we only care about aggregating the ACLs
            // from those objects which support them, just skip the ones that
            // don't.
            continue;
         }

         // walk the list of entries and add to the set of users who have ACL 
         // entries 
         AclEntryList aclEntries;
         error = pAcl->getEntries(&aclEntries);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }
         BOOST_FOREACH(const boost::shared_ptr<AclEntry>& pAclEntry, aclEntries)
         {
            uid_t uid = 0;
            error = pAclEntry->getUid(&uid);
            if (error)
               LOG_ERROR(error);
            else
               subUsers.insert(uid);
         }
      }

      // walk through our own ACL and correct it 
      boost::shared_ptr<Acl> pAcl;
      error = provider.getAcl(currentDir, &pAcl);
      if (error)
      {
         error.addProperty("description", "Could not get ACL from directory " + 
               currentDir.getAbsolutePath());
         return error;
      }

      AclEntryList aclEntries;
      std::set<uid_t> existingUsers;
      error = pAcl->getEntries(&aclEntries);
      if (error)
         return error;
      BOOST_FOREACH(const boost::shared_ptr<AclEntry>& pAclEntry, aclEntries)
      {
         uid_t uid = 0;
         error = pAclEntry->getUid(&uid);
         if (error)
            continue;

         // if user doesn't have permissions in any subdir, remove their
         // permissions from the parent dir
         if (subUsers.find(uid) == subUsers.end())
         {
            pAcl->removeEntry(*pAclEntry);
         }
         else
         {
            // user has some permissions in this folder--grant them 
            // execute permissions too
            pAclEntry->addPermission(AclExecute);
            existingUsers.insert(uid);
         }
      }

      // give permissions to any user we missed earlier 
      for (std::set<uid_t>::iterator newIt = subUsers.begin(); 
            newIt != subUsers.end(); newIt++)
      {
         // skip if we already got this user
         if (existingUsers.find(*newIt) != existingUsers.end())
            continue;

         // add a new entry for the user giving them execute rights
         error = addUidPerms(AclExecute, *newIt, pAcl.get());
         if (error)
            return error;
      }

      // whew! write out the new permissions
      error = pAcl->apply();
      if (error)
      {
         error.addProperty("description", "Could not apply execute ACL on " +
               currentDir.getAbsolutePath());
         return error;
      }
   }
   while (!currentDir.isEmpty() && currentDir != topDir);

   return Success();
}

Error applyAcl(const AclProvider& provider,
               uid_t requestUid, 
               const FilePath& path,
               bool isDirectory,
               const std::vector<uid_t>& users)
{
   bool canModify = false;

   // get the mode of the file
   struct stat st;
   if (::lstat(path.getAbsolutePath().c_str(), &st) == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      error.addProperty("path", path.getAbsolutePath());
      return error;
   }
   
   // don't try to change objects that aren't regular files or directories
   // (symlinks, sockets, etc.)
   if (!(S_ISREG(st.st_mode) || S_ISDIR(st.st_mode)))
      return Success();

   // we can modify this ACL if we own the file
   if (st.st_uid == requestUid)
      canModify = true;

   // derive ACL permission bits from user permission bits
   std::vector<AclPermission> permissions;
   if (st.st_mode & S_IRUSR)
      permissions.push_back(AclRead);
   if (st.st_mode & S_IWUSR)
      permissions.push_back(AclWrite);
   if (st.st_mode & S_IXUSR)
      permissions.push_back(AclExecute);

   // pull the file's existing ACL for modification
   boost::shared_ptr<Acl> pAcl;
   Error error = provider.getAcl(path, &pAcl);
   if (error)
   {
      if (isDirectory)
      {
         // we still prefer to have have ACLs in directories but we don't bother
         // with the ACL errors for directories if every user already has the same
         // POSIX style permissions as the owner. we test this by shifting the other
         // permissions up by 6 bits (2 x 3 bits per octal place -- 0000x -> 0x00)
         // to compare with the owner bits.
         bool othersWithAccess = (((st.st_mode & S_IRWXO) << 6) == (st.st_mode & S_IRWXU));
         if (!pAcl && othersWithAccess)
         {
            return Success();
         }
      }
      return error;
   }
   // clean out all the existing entries
   AclEntryList aclEntries;
   error = pAcl->getEntries(&aclEntries);
   if (error)
      return error;
   BOOST_FOREACH(const boost::shared_ptr<AclEntry>& pAclEntry, aclEntries)
   {
      // if this entry corresponds to the requesting UID, let them modify
      // the ACL
      if (!canModify)
      {
         uid_t uid = 0;
         error = pAclEntry->getUid(&uid);
         if (!error && uid == requestUid)
         {
            canModify = true;
         }
      }

      // we're removing all the entries 
      pAcl->removeEntry(*pAclEntry);
   }

   // at this point we should know if we can modify the ACL or not; if not, 
   // bail out now
   if (!canModify) 
      return systemError(EACCES, ERROR_LOCATION);

   // add new ACL_USER entries for each user with permissions; exclude the 
   // owner of the file, unless this is a directory (in which case we want 
   // all users to be explicitly ACL'ed so that content created by other users
   // inherits an ACL that makes it accessible to the owner)
   uid_t excludeUid = 0;
   if (!isDirectory) 
      excludeUid = st.st_uid;

   error = createAcl(permissions, users, excludeUid, pAcl.get());

   // apply the ACL
   if (!error)
      error = pAcl->apply();

   return error;
}

bool excludeRProjFilter(const FileInfo& fileInfo)
{
   std::string path = fileInfo.absolutePath();

   // ignore directories beneath .Rproj.user (we don't want users to be able to
   // see each others' private session state), but not "shared"
   if (fileInfo.isDirectory() &&
       boost::algorithm::contains(path, "/.Rproj.user/") &&
       !boost::algorithm::contains(path, "/.Rproj.user/shared"))
   {
      return false;
   }
   return true;
}

Error applyRecursive(const AclProvider& provider,
                     uid_t requestUid,
                     const std::vector<uid_t>& userIds,
                     const FilePath& dir,
                     std::vector<std::string>* pFailedPaths,
                     bool* pAnySucceeded)
{
   core::system::FileScannerOptions options;
   options.recursive = true;
   options.filter = excludeRProjFilter;
   tree<FileInfo> projectContents;

   // populate file information
   Error error = core::system::scanFiles(core::toFileInfo(dir),
            options, &projectContents);
   if (error)
   {
      error.addProperty("description", "Could not read project files in " + 
           dir.getAbsolutePath());
      return error;
   }

   for (tree<FileInfo>::iterator it = projectContents.begin();
        it != projectContents.end(); it++)
   {
      error = applyAcl(provider, requestUid,
            FilePath(it->absolutePath()), it->isDirectory(), userIds);
      if (error)
         pFailedPaths->push_back(it->absolutePath());
      else
         *pAnySucceeded = true;
   }
   return Success();
}

Error extractSpecObjects(const json::Object& spec, 
                         std::vector<std::string> *pProjectPaths, 
                         std::vector<std::string> *pFilePaths)
{
   Error error;
   json::Object::Iterator it = spec.find(kAclObjects);
   if (it != spec.end() && (*it).getValue().isArray())
   {
      const json::Array& objects = (*it).getValue().getArray();
      for (json::Array::Iterator objIt = objects.begin();
           objIt != objects.end();
           objIt++) 
      {
         if (!(*objIt).isObject())
            continue;

         // extract object name and path (ensure both exist and are of the 
         // expected type
         const json::Object& obj = (*objIt).getObject();
         json::Object::Iterator
            objType = obj.find(kAclObjectType),
            objPath = obj.find(kAclObjectPath);
         if (objType == obj.end() || objPath == obj.end() ||
             !(*objType).getValue().isString() ||
             !(*objPath).getValue().isString())
            continue;

         if ((*objType).getValue().getString() == kAclObjectTypeFile &&
             pFilePaths)
         {
            pFilePaths->push_back((*objPath).getValue().getString());
         }
         else if ((*objType).getValue().getString() == kAclObjectTypeProject &&
                  pProjectPaths)
         {
            pProjectPaths->push_back((*objPath).getValue().getString());
         }
      }
   }
   else
   {
      error = Error(json::errc::ParamMissing, ERROR_LOCATION);
      error.addProperty("description", "ACL job spec must include list of "
            "objects to apply job to.");
      return error;
   }
   return Success();
}


Error executeApplyJob(const AclProvider& provider, 
      uid_t requestUid, const FilePath& sharingRootDir,
      const json::Object& spec, std::vector<std::string> *pFailedPaths)
{
   Error error, failedPathError;
   bool anySucceeded = false;

   // extract the list of user IDs to apply
   std::vector<int> intUids;
   json::Object::Iterator it = spec.find(kAclUids);
   if (it != spec.end() && (*it).getValue().isArray())
      (*it).getValue().getArray().toVectorInt(intUids);
   else
      return Error(json::errc::ParamMissing, ERROR_LOCATION);
   std::vector<uid_t> uids(intUids.begin(), intUids.end());

   // extract the list of usernames to apply
   // in some cases, the requestor will only have names available (launcher sessions)
   // so we need to translate the names into uids
   std::vector<std::string> usernames;
   json::Object::Iterator nameIt = spec.find(kAclUsernames);
   if (nameIt != spec.end() && (*nameIt).getValue().isArray())
      (*nameIt).getValue().getArray().toVectorString(usernames);

   if (!usernames.empty())
   {
      for (const std::string& username : usernames)
      {
         core::system::User user;
         Error error = core::system::User::getUserFromIdentifier(username, user);
         if (error)
         {
            error.addProperty("description", "Could not get user id for shared user: " + username);
            LOG_ERROR(error);
         }

         uids.push_back(user.getUserId());
      }
   }

   // extract the list of objects to apply them to
   std::vector<std::string> projectPaths;
   std::vector<std::string> filePaths;
   error = extractSpecObjects(spec, &projectPaths, &filePaths);
   if (error)
      return error;

   BOOST_FOREACH(const std::string& projectPath, projectPaths)
   {
      // apply ACL to a directory recursively
      FilePath projPath(projectPath);
      error = applyRecursive(provider, requestUid, uids, projPath, pFailedPaths,
                             &anySucceeded);
      if (error)
         return error;

      // apply to parent directories as necessary
      error = fixParentAcls(provider, projPath, sharingRootDir);
      if (error)
         return error;
   }

   BOOST_FOREACH(const std::string& filePath, filePaths)
   {
      // apply ACL to single file (typically used for project entry file)
      error = applyAcl(provider, requestUid, FilePath(filePath), false, uids);
      if (error)
      {
         failedPathError = error;
         pFailedPaths->push_back(filePath);
      }
      else
         anySucceeded = true;
   }

   // return an error if we couldn't set ACLs on any files (probably a systemic
   // problem)
   if (!anySucceeded)
   {
      if (failedPathError)
         error = failedPathError;
      else
         error = systemError(boost::system::errc::not_supported, 
               ERROR_LOCATION);
      error.addProperty("description", "Could not change ACLs on any of the "
            "requested paths. Ensure that the file system supports access "
            "control lists.");
      return error;
   }
   return Success();
}

Error executeResetJob(const AclProvider& provider, const json::Object& spec, 
      std::vector<std::string> *pFailedPaths)
{
   // extract the list of files to reset
   std::vector<std::string> filePaths;
   Error error = extractSpecObjects(spec, NULL, &filePaths);
   if (error)
      return error;

   BOOST_FOREACH(const std::string& filePath, filePaths)
   {
      error = provider.resetAcl(FilePath(filePath));
      if (error)
         return error;
   }

   return Success();
}

Error executeAclJob(uid_t requestUid, 
      const FilePath& sharingRootDir,
      const std::string& specIn, 
      std::vector<std::string> *pFailedPaths)
{
   Error error;

   // parse the job spec
   json::Value jobSpec;
   if (jobSpec.parse(specIn) ||
       !jobSpec.isObject())
   {
      error = Error(json::errc::ParseError, ERROR_LOCATION);
      error.addProperty("description", "Bad ACL job specification.");
      return error;
   }
   const json::Object& spec = jobSpec.getObject();

   std::string operation;
   error = json::readObject(spec, kAclOperation, operation);
   if (error)
   {
      return error;
   }

   // Read metadata for ACL provider
   std::string version, principalType, domain;
   error = json::readObject(spec, kAclVersion, version, 
      kAclPrincipalType, principalType, 
      kAclDomain, domain);
   if (error)
      return error;

   boost::shared_ptr<AclProvider> pProvider;
   error = createProvider(version, principalType, domain, &pProvider);
   if (error)
      return error;

   if (operation == kAclOpApplyAcl) 
   {
      return executeApplyJob(*pProvider, requestUid, sharingRootDir, spec, pFailedPaths);
   }
   else if (operation == kAclOpResetMask)
   {
      return executeResetJob(*pProvider, spec, pFailedPaths);
   }
   else
   {
      error = Error(json::errc::ParseError, ERROR_LOCATION);
      error.addProperty("description", "Unknown ACL operation '" + 
            operation + "'.");
      return error;
   }

   return Success();
}

Error executeJob(int argc, char* const argv[], 
      std::vector<std::string>* pFailedPaths)
{
   // restore root privilege
   if (core::system::realUserIsRoot())
   {
      Error error = core::system::restoreRoot();
      if (error)
      {
         error.addProperty("description", "Could not restore root privilege.");
         return error;
      }
   }

   // drop unneeded capabilities 
   Error error = dropCaps();
   if (error) 
   {
      error.addProperty("description", "Could not drop capabilities.");
      return error;
   }

   // read UID of requesting user
   if (argc < 2) 
      return Error(json::errc::ParamMissing, ERROR_LOCATION);
   uid_t requestUid = safe_convert::stringTo(argv[1], 0);
   FilePath sharingRootDir;
   if (argc > 2)
   {
      sharingRootDir = FilePath(argv[2]);
      if (!sharingRootDir.isEmpty() && !sharingRootDir.exists())
      {
            LOG_WARNING_MESSAGE("The shared project root directory does not exist at " +
                                sharingRootDir.getAbsolutePath() + ", ignored");
      }
   }

   // read job spec from standard input (supplied by rserver)
   std::string json;
   std::getline(std::cin, json);

   return executeAclJob(requestUid, sharingRootDir, json, pFailedPaths);
}

} // namespace acls
} // namespace server
} // namespace rstudio

int main(int argc, char* const argv[]) 
{
   using namespace rstudio::server;
   using namespace rstudio::server::acls;
   try
   {
      // initialize log
      core::log::setProgramId("rserver-acls");
      core::system::initializeSystemLog("rserver-acls", core::log::LogLevel::WARN);

      // catch unhandled exceptions
      Error error = core::crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      json::Object result;
      std::vector<std::string> failedPaths;

      // create the ACL provider
      error = executeJob(argc, argv, &failedPaths);

      if (error)
      {
         result[kAclResultSucceeded] = false;
         if (error.getProperty("description").empty())
            result[kAclResultErrorMsg] = error.getSummary() + " (" + error.getLocation().asString() + ")";
         else
            result[kAclResultErrorMsg] = error.getProperty("description") + 
               " " + error.getSummary();
         result[kAclResultFailedPaths] = json::Array();
      }
      else
      {
         result[kAclResultSucceeded] = true;
         result[kAclResultErrorMsg] = "";
         result[kAclResultFailedPaths] = json::toJsonArray(failedPaths);
      }

      // write the result to stdout
      result.write(std::cout);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}
