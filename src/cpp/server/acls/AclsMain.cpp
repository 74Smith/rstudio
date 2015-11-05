/*
 * AclsMain.cpp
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


#include <iostream>
#include <stdio.h>
#include <pwd.h>

#include <boost/algorithm/string.hpp>

#include <sys/acl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/capability.h>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/SafeConvert.hpp>
#include <core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RUserData.hpp>

#include <core/collection/Tree.hpp>

#include <core/system/FileScanner.hpp>

#include <acls/AclsConstants.hpp>

using namespace rstudio;
using namespace rstudio::core;

namespace
{

Error dropCaps()
{
   cap_value_t needed[] = { CAP_FOWNER };
   cap_t caps;

   // get and then clear the initial set of capabilities
   caps = cap_get_proc();
   if (caps == NULL) 
      return systemError(errno, ERROR_LOCATION);
   if (::cap_clear(caps))
      return systemError(errno, ERROR_LOCATION);

   // set up the capability we need
   if (::cap_set_flag(caps, CAP_EFFECTIVE, 1, needed, CAP_SET))
      return systemError(errno, ERROR_LOCATION);
   if (::cap_set_flag(caps, CAP_PERMITTED, 1, needed, CAP_SET))
      return systemError(errno, ERROR_LOCATION);

   // apply the new set of capabilities
   if (::cap_set_proc(caps))
      return systemError(errno, ERROR_LOCATION);

   return Success();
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
      uid_t excludeUid, acl_t* pAcl)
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

   // calculate the new ACL's mask
   if (::acl_calc_mask(pAcl) != 0)
      return systemError(errno, ERROR_LOCATION);

   return Success();
}

Error applyAcl(uid_t requestUid, 
               const char* filePath,
               bool isDirectory,
               const std::vector<uid_t>& users)
{
   bool canModify = false;

   // get the mode of the file
   struct stat st;
   if (::stat(filePath, &st) == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      error.addProperty("path", filePath);
      return error;
   }

   // we can modify this ACL if we own the file
   if (st.st_uid == requestUid)
      canModify = true;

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
         // if this entry corresponds to the requesting UID, let them modify
         // the ACL
         if (!canModify)
         {
            uid_t* pUid = static_cast<uid_t*>(::acl_get_qualifier(entry));
            if (pUid != NULL && *pUid == requestUid)
               canModify = true;
         }

         // it's OK if this fails (it may be an ACL entry not managed by this
         // feature)
         ::acl_delete_entry(acl, entry);
      }
      ok = ::acl_get_entry(acl, ACL_NEXT_ENTRY, &entry);
   }

   // at this point we should know if we can modify the ACL or not; if not, 
   // bail out now
   if (!canModify) 
      return systemError(EACCES, ERROR_LOCATION);

   // add new ACL_USER entries for each user with permissions; exclude the 
   // owner of the file, unless this is a directory (in which case we want 
   // all users to be explicitly ACL'ed)
   uid_t excludeUid = 0;
   if (!isDirectory) 
      excludeUid = st.st_uid;

   Error error = createAcl(userPerm, users, excludeUid, &acl);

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

Error applyRecursive(uid_t requestUid,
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
      return error;

   for (tree<FileInfo>::iterator it = projectContents.begin();
        it != projectContents.end(); it++)
   {
      error = applyAcl(requestUid,
            it->absolutePath().c_str(), it->isDirectory(), userIds);
      if (error)
         pFailedPaths->push_back(it->absolutePath());
      else
         *pAnySucceeded = true;
   }
   return Success();
}

Error executeAclJob(uid_t requestUid, const std::string& specIn, 
      std::vector<std::string> *pFailedPaths)
{
   Error error, failedPathError;
   json::Object::const_iterator it;
   bool anySucceeded = false;

   // parse the job spec
   json::Value jobSpec;
   if (!core::json::parse(specIn, &jobSpec) || 
       jobSpec.type() != json::ObjectType) 
   {
      error = Error(json::errc::ParseError, ERROR_LOCATION);
      error.addProperty("description", "Bad ACL job specification.");
      return error;
   }
   json::Object spec = jobSpec.get_obj();

   // extract the list of user IDs to apply
   std::vector<int> intUids;
   it = spec.find(kAclUids);
   if (it != spec.end() && it->second.type() == json::ArrayType)
      json::fillVectorInt(it->second.get_array(), &intUids);
   else
      return Error(json::errc::ParamMissing, ERROR_LOCATION);
   std::vector<uid_t> uids(intUids.begin(), intUids.end());

   // extract the list of objects to apply them to
   it = spec.find(kAclObjects);
   if (it != spec.end() && it->second.type() == json::ArrayType)
   {
      json::Array objects = it->second.get_array();
      for (json::Array::iterator objIt = objects.begin();
           objIt != objects.end();
           objIt++) 
      {
         if (objIt->type() != json::ObjectType) 
            continue;

         // extract object name and path (ensure both exist and are of the 
         // expected type
         json::Object obj = objIt->get_obj();
         json::Object::const_iterator 
            objType = obj.find(kAclObjectType),
            objPath = obj.find(kAclObjectPath);
         if (objType == obj.end() || objPath == obj.end() ||
             objType->second.type() != json::StringType ||
             objPath->second.type() != json::StringType)
            continue;

         if (objType->second.get_str() == kAclObjectTypeFile)
         {
            // apply ACL to single file (typically used for project entry file)
            error = applyAcl(requestUid, 
                  objPath->second.get_str().c_str(), false, uids);
            if (error)
            {
               failedPathError = error;
               pFailedPaths->push_back(objPath->second.get_str());
            }
            else
               anySucceeded = true;
         }
         else if (objType->second.get_str() == kAclObjectTypeProject)
         {
            // apply ACL to entire project
            error = applyRecursive(requestUid, uids, 
                  FilePath(objPath->second.get_str()), pFailedPaths,
                  &anySucceeded);
            if (error)
               return error;
         }
      }
   }
   else
   {
      error = Error(json::errc::ParamMissing, ERROR_LOCATION);
      error.addProperty("description", "ACL job spec must include list of "
            "user IDs to grant access to.");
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

Error executeJob(int argc, char* const argv[], 
      std::vector<std::string>* pFailedPaths)
{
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

   // read job spec from standard input (supplied by rserver)
   std::string json;
   std::getline(std::cin, json);

   return executeAclJob(requestUid, json, pFailedPaths);
}

} // anonymous namespace

int main(int argc, char* const argv[]) 
{
   try
   { 
      json::Object result;

      // execute the spec 
      std::vector<std::string> failedPaths;
      Error error = executeJob(argc, argv, &failedPaths);
      if (error)
      {
         result[kAclResultSucceeded] = false;
         if (error.getProperty("description").empty())
            result[kAclResultErrorMsg] = error.summary();
         else
            result[kAclResultErrorMsg] = error.getProperty("description") + 
               " " + error.summary();
         result[kAclResultFailedPaths] = json::Array();
      }
      else
      {
         result[kAclResultSucceeded] = true;
         result[kAclResultErrorMsg] = "";
         result[kAclResultFailedPaths] = json::toJsonArray(failedPaths);
      }

      // write the result to stdout
      json::write(result, std::cout);

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}
