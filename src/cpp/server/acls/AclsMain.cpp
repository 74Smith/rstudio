/*
 * AclsMain.cpp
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


#include <iostream>
#include <stdio.h>
#include <pwd.h>
#include <grp.h>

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
   // CAP_DAC_OVERRIDE -- allows us to write to the rserver-acls.log file
   // even after restoring privileges
   cap_value_t needed[] = { CAP_FOWNER, CAP_DAC_READ_SEARCH,
                            CAP_DAC_OVERRIDE };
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
                  Acl* pAcl, bool setDefault)
{
   boost::shared_ptr<AclEntry> pAclEntry;
   Error error = pAcl->createEntry(uid, &pAclEntry, setDefault);
   if (error)
      return error;

   BOOST_FOREACH(const AclPermission& permission, permissions)
   {
      pAcl->addPermission(pAclEntry, permission);
   }

   return Success();
}

Error addUidPerms(AclPermission permission, uid_t uid, Acl* pAcl, bool setDefault)
{
   std::vector<AclPermission> permissions;
   permissions.push_back(permission);
   return addUidPerms(permissions, uid, pAcl, setDefault);
}

// This function takes the username, that user's default group id, and the group id to check for in the user.
// the user's default group id is needed because getgrouplist takes an extra group id, that it always returns that
// can be anything but the toCheckGroupId
bool userInGroup(const std::string& username,
                 const uid_t& defaultGroupId,
                 const gid_t& toCheckGroupId)
{
   // get the groups for the user - we start with 250 groups which should be enough for most cases
   // if it is not, resize the vector with the correct amount of groups and try again
   int numGroups = 250;
   int lastGroupSize = numGroups;
   int ct = 0;
   std::vector<gid_t> gids(numGroups);
   while (getgrouplist(username.c_str(), defaultGroupId, gids.data(), &numGroups) == -1)
   {
      if (numGroups == lastGroupSize)
      {
         LOG_WARNING_MESSAGE("Call to getgrouplist failed for user: " + username);
         return false;
      }
      else if (ct != 0)
      {
         LOG_WARNING_MESSAGE("Call to getgrouplist failed twice in a row for: " + username);
         return false;
      }
      gids.resize(numGroups);
      ct++;
   }

   std::string groupStr;
   for (int i = 0; i < numGroups; i++)
   {
      if (gids[i] == toCheckGroupId)
         return true;
   }

   return false;
}

struct UserCacheEntry {
   std::string username;
   gid_t gid;
};

// In case we are going through a lot of directories and using ldap for password entries, keep a cache
// of uid to user info. Returns the username as a value and primary gid as a parameter and empty username
// in case of an error.
std::string lookupUsername(const uid_t& uid, gid_t* pGid)
{
   static std::map<uid_t, UserCacheEntry> s_uidToUserMap;

   auto it = s_uidToUserMap.find(uid);
   if (it != s_uidToUserMap.end())
   {
      *pGid = it->second.gid;
      return it->second.username;
   }

   struct passwd* pPasswd = ::getpwuid(uid);
   std::string username;
   if (pPasswd == nullptr)
   {
      LOG_WARNING_MESSAGE("Skipping dir acl for user with missing passwd entry with uid: " + std::to_string(uid));
      username = "";
      *pGid = 0;
   }
   else
   {
      username = pPasswd->pw_name;
      *pGid = pPasswd->pw_gid;
   }
   UserCacheEntry newEnt;
   newEnt.username = username;
   newEnt.gid = *pGid;
   s_uidToUserMap[uid] = newEnt;
   return username;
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
         // Using setDefault=true so there's a default acl for the project directory
         error = addUidPerms(userPerm, users[i], pAcl, true);
         if (error)
            return error;
      }
   }

   return Success();
}


// Does the dir have --x access for all parent dirs (i.e. so 'ls dir' works for any user
bool hasOtherAccess(const FilePath& startDir)
{
   FilePath currentDir = startDir;
   do
   {
      struct stat dirStat;
      if (::lstat(currentDir.getAbsolutePath().c_str(), &dirStat) == -1)
         return false;
      if (!(dirStat.st_mode & S_IXOTH))
         return false;
      currentDir = currentDir.getParent();
      if (currentDir.isEmpty() || currentDir.getAbsolutePath() == "/")
         break;
   } while (true);
   return true;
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

   LOG_DEBUG_MESSAGE("Checking parent directory permissions for: " + projectPath.getAbsolutePath() + " with project sharing root: " + sharingRootDir.getAbsolutePath());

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

      // get the mode of the file
      struct stat currentDirStat;
      if (::lstat(currentDir.getAbsolutePath().c_str(), &currentDirStat) == -1)
      {
         Error statError = systemError(errno, ERROR_LOCATION);
         statError.addProperty("path", projectPath);
         LOG_WARNING_MESSAGE("Error accessing project parent dir: " + statError.asString());
         break;
      }

      // No need to add --x if everyone has it already. Assuming that if we have --x for
      // this directory, we'll have it for its parent directories as well
      if (currentDirStat.st_mode & S_IXOTH)
      {
         if (hasOtherAccess(currentDir.getParent()))
         {
            LOG_DEBUG_MESSAGE("Not adding parent dir acl, found --x for all users for: " + currentDir.getAbsolutePath());
            break;
         }
         else
            LOG_DEBUG_MESSAGE("Current dir has other --x but parent does not so adding acls anyway for: " + currentDir.getAbsolutePath());
      }

      gid_t currentDirGid;
      bool checkGroupPerms = false;
      if (currentDirStat.st_mode & S_IXGRP)
      {
         checkGroupPerms = true;
         currentDirGid = currentDirStat.st_gid;

         LOG_DEBUG_MESSAGE("Checking group perms for gid: " + std::to_string(currentDirGid) + " with --x for dir: " + currentDir.getAbsolutePath());
      }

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
         LOG_WARNING_MESSAGE("Unable to list directory - directory acls not updated: " + error.asString());
         break;
      }

      // walk through our own ACL and correct it
      boost::shared_ptr<Acl> pAcl;
      error = provider.getAcl(currentDir, &pAcl);
      if (error)
      {
         error.addProperty("description", "Could not get ACL from directory " +
               currentDir.getAbsolutePath() + " acl type: " + provider.name());
         LOG_DEBUG_MESSAGE("Unable to get acls for parent directory - acls not updated: " + error.asString());

         // this used to return an error for the apply_acl but there's a use case where the project directory is itself
         // not an NFS directory, but instead contains nfs directories as separate mounts for each user.
         // In this case, we'll assume that users can access that directory and not try to update acls on it.
         break;
      }

      if (checkGroupPerms && !pAcl->hasGroupPermission(AclExecute))
      {
         checkGroupPerms = false;
         LOG_DEBUG_MESSAGE("Missing group permissions for primary group - not checking group perms");
      }

      // walk through each sub-dir and read the ACLs to discover the set of 
      // users who need access
      std::set<uid_t> subUsers;
      std::set<uid_t> checkedUsers;
      for (tree<FileInfo>::iterator it = subDirs.begin();
           it != subDirs.end(); it++)
      {
         // skip "top" directory itself, and the directory we're walking
         if (it->absolutePath() == topDir.getAbsolutePath() ||
             it->absolutePath() == currentDir.getAbsolutePath())
            continue;

         boost::shared_ptr<Acl> pAcl;
         std::string subDirPath = it->absolutePath();
         provider.getAcl(FilePath(subDirPath), &pAcl);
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
            {
               error.addProperty("path", subDirPath);
               LOG_ERROR(error);
            }
            else
            {
               if (checkedUsers.find(uid) != checkedUsers.end())
                  continue;

               // We found an acl on a sub-dir for this user - if the group has --x and
               // the user is in the group, avoid adding an acl for that user since some parent dirs
               // do not support acls - i.e. switching file systems but where the admin has already set
               // perms based on group
               bool addAclForUser = true;
               if (checkGroupPerms)
               {
                  gid_t checkUserGid;
                  const std::string& checkUsername = lookupUsername(uid, &checkUserGid);
                  if (checkUsername.empty())
                  {
                     LOG_WARNING_MESSAGE("Skipping dir acl for user with missing passwd entry with uid: " + std::to_string(uid));
                     addAclForUser = false;
                  }
                  else
                  {
                     if (checkUserGid == currentDirGid)
                     {
                        LOG_DEBUG_MESSAGE("Skipping dir acl for user: " + checkUsername + " - member of primary group: " + std::to_string(currentDirGid));
                        addAclForUser = false;
                     }
                     else if (userInGroup(checkUsername, checkUserGid, currentDirGid))
                     {
                        LOG_DEBUG_MESSAGE("Skipping dir acl for user: " + checkUsername + " - member of aux group: " + std::to_string(currentDirGid));
                        addAclForUser = false;
                     }
                  }
               }

               if (addAclForUser)
               {
                  subUsers.insert(uid);
               }
               checkedUsers.insert(uid);
            }
         }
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
         {
            LOG_DEBUG_MESSAGE("Ignoring acl entry with no uid for path: " + currentDir.getAbsolutePath());
            continue;
         }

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
            pAcl->addPermission(pAclEntry, AclExecute);
            existingUsers.insert(uid);
         }
      }

      std::string addedUserStr;

      // give permissions to any user we missed earlier 
      for (std::set<uid_t>::iterator newIt = subUsers.begin(); 
            newIt != subUsers.end(); newIt++)
      {
         // skip if we already got this user
         if (existingUsers.find(*newIt) != existingUsers.end())
            continue;

         // add a new entry for the user giving them execute rights by with setDefault=false so we don't
         // propagate the "--x" perms to new files
         error = addUidPerms(AclExecute, *newIt, pAcl.get(), false);
         if (error)
            return error;

         addedUserStr += " " + std::to_string(*newIt);
      }

      // whew! write out the new permissions
      error = pAcl->apply();
      if (error)
      {
         error.addProperty("description", "Could not apply execute ACL on " +
               currentDir.getAbsolutePath() + " with acl type: " + provider.name());
         return error;
      }

      if (!addedUserStr.empty())
         LOG_DEBUG_MESSAGE("Added --x acls to: " + currentDir.getAbsolutePath() + " for uids: " + addedUserStr);
      else
         LOG_DEBUG_MESSAGE("No new users need --x acls for: " + currentDir.getAbsolutePath());
   }
   while (!currentDir.isEmpty() && currentDir != topDir);

   return Success();
}


bool canModifyAcl(const AclProvider& provider, uid_t requestUid, const FilePath& path)
{
   // get the mode of the file
   struct stat st;
   if (::lstat(path.getAbsolutePath().c_str(), &st) == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      LOG_DEBUG_MESSAGE("Error accessing path: " + path.getAbsolutePath() + " error: " + error.asString());
      return false;
   }

   // we can modify this ACL if we own the file
   if (st.st_uid == requestUid)
      return true;

   // pull the file's existing ACL for modification
   boost::shared_ptr<Acl> pAcl;
   Error error = provider.getAcl(path, &pAcl);
   if (error)
   {
      LOG_DEBUG_MESSAGE("Error retrieving acl for path: " + path.getAbsolutePath() + " error: " + error.asString());
      return false;
   }
   AclEntryList aclEntries;
   error = pAcl->getEntries(&aclEntries);
   if (error)
   {
      LOG_DEBUG_MESSAGE("Error getting acl entries: " + error.asString());
      return false;
   }
   BOOST_FOREACH(const boost::shared_ptr<AclEntry>& pAclEntry, aclEntries)
   {
      // if this entry corresponds to the requesting UID, let them modify
      // the ACL
      uid_t uid = 0;
      error = pAclEntry->getUid(&uid);
      if (!error && uid == requestUid)
      {
         return true;
      }
      else if (error)
         LOG_DEBUG_MESSAGE("Error retrieving uid for acl: " + error.asString() + " for path: " + path.getAbsolutePath());
   }
   return false;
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

   std::string modeStr;

   // derive ACL permission bits from user permission bits
   std::vector<AclPermission> permissions;
   if (st.st_mode & S_IRUSR)
   {
      permissions.push_back(AclRead);
      modeStr = "r";
   }
   else
      modeStr = "-";
   if (st.st_mode & S_IWUSR)
   {
      permissions.push_back(AclWrite);
      modeStr += "w";
   }
   else
      modeStr += "-";
   if (st.st_mode & S_IXUSR)
   {
      permissions.push_back(AclExecute);
      modeStr += "x";
   }
   else
      modeStr += "-";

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
            LOG_DEBUG_MESSAGE("Skipping acl for directory with 'other' access: " + path.getAbsolutePath());
            return Success();
         }
      }
      return error;
   }
   // clean out all the existing entries
   AclEntryList aclEntries;
   error = pAcl->getEntries(&aclEntries);
   if (error)
   {
      LOG_DEBUG_MESSAGE("Error getting acl entries: " + error.asString());
      return error;
   }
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
         else
            LOG_DEBUG_MESSAGE("Error retrieving uid for acl: " + error.asString() + " for path: " + path.getAbsolutePath());
      }

      // we're removing all the entries 
      pAcl->removeEntry(*pAclEntry);
   }

   // at this point we should know if we can modify the ACL or not; if not, 
   // bail out now
   if (!canModify)
   { 
      LOG_DEBUG_MESSAGE("Did not find acl for uid: " + std::to_string(requestUid));
      return systemError(EACCES, ERROR_LOCATION);
   }

   // add new ACL_USER entries for each user with permissions; exclude the 
   // owner of the file, unless this is a directory (in which case we want 
   // all users to be explicitly ACL'ed so that content created by other users
   // inherits an ACL that makes it accessible to the owner)
   uid_t excludeUid = 0;
   if (!isDirectory) 
      excludeUid = st.st_uid;


   std::string userIdStr;
   for (uid_t uid : users)
   {
      if (uid != excludeUid)
         userIdStr += " " + std::to_string(uid);
   }

   LOG_DEBUG_MESSAGE("Reset acls for path: " + path.getAbsolutePath() + " to: " + modeStr + " for uids: " + userIdStr);
   error = createAcl(permissions, users, excludeUid, pAcl.get());

   // apply the ACL
   if (!error)
   {
      error = pAcl->apply();
      if (error)
         LOG_DEBUG_MESSAGE("Error applying the acl: " + error.asString());
   }
   else
      LOG_DEBUG_MESSAGE("Error applying the acl: " + error.asString());

  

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
      {
         LOG_DEBUG_MESSAGE("Error applying acl to path: " + it->absolutePath() + ": " + error.asString());

         pFailedPaths->push_back(it->absolutePath());
      }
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
            "control lists. Configured to use acl-type: " + provider.name());
      return error;
   }
   return Success();
}

Error executeResetJob(const AclProvider& provider,
                      uid_t requestUid,
                      const json::Object& spec,
                      std::vector<std::string> *pFailedPaths)
{
   // extract the list of files to reset
   std::vector<std::string> filePaths;
   Error error = extractSpecObjects(spec, NULL, &filePaths);
   if (error)
      return error;

   BOOST_FOREACH(const std::string& filePath, filePaths)
   {
      FilePath path(filePath);

      // Ensure the requestUid has access to write this file
      if (!canModifyAcl(provider, requestUid, path))
      {
         return systemError(boost::system::errc::permission_denied, "User id: " + std::to_string(requestUid) + " missing write acls and not owner for: " + path.getAbsolutePath(), ERROR_LOCATION);
      }

      // It must also have write access to the parent directory since it will be used to
      // get the acls to assign to the file.
      if (!canModifyAcl(provider, requestUid, path.getParent()))
      {
         return systemError(boost::system::errc::permission_denied, "User id: " + std::to_string(requestUid) + " missing write acls and not owner for parent path: " + path.getParent().getAbsolutePath(), ERROR_LOCATION);
      }

      LOG_DEBUG_MESSAGE("Resetting acls of shared project file: " + path.getAbsolutePath() + " to those of dir: " + path.getParent().getAbsolutePath());
      error = provider.resetAcl(path);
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

   LOG_DEBUG_MESSAGE("Running acl job: " + specIn);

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
      return executeResetJob(*pProvider, requestUid, spec, pFailedPaths);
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
      core::system::initializeLog("rserver-acls", core::log::LogLevel::WARN);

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
