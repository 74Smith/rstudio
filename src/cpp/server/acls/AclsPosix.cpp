/*
 * AclsPosix.cpp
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

#include "AclsPosix.hpp"

#include <boost/make_shared.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>

#include <core/Log.hpp>

#include <acl/libacl.h>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace acls {

namespace {

int PosixAclPermission(AclPermission permission)
{
   switch(permission)
   {
      case AclRead:
         return ACL_READ;
      case AclWrite:
         return ACL_WRITE;
      default:
      case AclExecute:
         return ACL_EXECUTE;
   }
}

} // anonymous namespace

// -----------------------------------------------------------------------------
// PosixAclEntry: POSIX compatible ACL entry
// -----------------------------------------------------------------------------

PosixAclEntry::PosixAclEntry(const acl_entry_t& source, const bool setDefault):
   entry_(source),
   setDefault_(setDefault)
{
   // eagerly fetch the permission set associated with the entry
   ::acl_get_permset(entry_, &perms_);
}

PosixAclEntry::~PosixAclEntry()
{
   // clean up memory 
   ::acl_free(entry_);
}

Error PosixAclEntry::hasPermission(AclPermission permission, bool* pPresent)
{
   int result = ::acl_get_perm(perms_, PosixAclPermission(permission));
   if (result == 1)
   {
      *pPresent = true;
      return Success();
   }
   else if (result == 0)
   {
      *pPresent = false;
      return Success();
   }
   return systemError(errno, ERROR_LOCATION);
}

Error PosixAclEntry::addPermission(AclPermission permission)
{
   if (::acl_add_perm(perms_, PosixAclPermission(permission)) != 0)
      return systemError(errno, ERROR_LOCATION);
   return Success();
}

Error PosixAclEntry::removePermission(AclPermission permission)
{
   if (::acl_delete_perm(perms_, PosixAclPermission(permission)) != 0)
      return systemError(errno, ERROR_LOCATION);
   return Success();
}


Error PosixAclEntry::getUid(uid_t* pUid)
{
   uid_t* pEntryUid = static_cast<uid_t*>(::acl_get_qualifier(entry_));
   if (pEntryUid)
   {
      *pUid = *pEntryUid;
      return Success();
   }
   LOG_DEBUG_MESSAGE("No uid associated with nfs3 acl - errno: " + std::to_string(errno));
   return systemError(errno, ERROR_LOCATION);
}

acl_entry_t PosixAclEntry::entry() const
{
   return entry_;
}

// -----------------------------------------------------------------------------
// PosixAcl: POSIX compatible ACL 
// -----------------------------------------------------------------------------

PosixAcl::PosixAcl(const acl_t& source, const core::FilePath& path)
{
   acl_ = source;
   path_ = path;
}

PosixAcl::~PosixAcl()
{
   // clean up memory 
   ::acl_free(acl_);
}

Error PosixAcl::getEntries(AclEntryList *pEntryList)
{
   acl_entry_t entry = { 0 };

   int ok = ::acl_get_entry(acl_, ACL_FIRST_ENTRY, &entry);
   while (ok == 1)
   {
      acl_tag_t entryTag;

      if (::acl_get_tag_type(entry, &entryTag) == 0)
      {
          // specific user entries like: user::xyz:---
          if (entryTag == ACL_USER)
          {
             pEntryList->push_back(boost::make_shared<PosixAclEntry>(entry, false));
          }
          // the group acl like: group:---
          else if (entryTag == ACL_GROUP_OBJ)
          {
             if (acl_get_permset(entry, &groupPerms_) == 0) {
                groupPermsSet_ = true;
                LOG_DEBUG_MESSAGE("Found group permset in acl");
             }
             else
                LOG_ERROR_MESSAGE("Error getting permset from group obj");
          }
      }

      // move on to next ACL entry
      ok = ::acl_get_entry(acl_, ACL_NEXT_ENTRY, &entry);
   }
   return Success();
}

Error PosixAcl::createEntry(uid_t uid, boost::shared_ptr<AclEntry>* pEntry, const bool setDefault)
{
   // create the entry and specify the user
   acl_entry_t entry = { 0 };
   if (::acl_create_entry(&acl_, &entry) != 0)
      return systemError(errno, ERROR_LOCATION);
   if (::acl_set_tag_type(entry, ACL_USER) != 0)
      return systemError(errno, ERROR_LOCATION);
   if (::acl_set_qualifier(entry, &uid) != 0)
      return systemError(errno, ERROR_LOCATION);

   // return new wrapper instance
   pEntry->reset(new PosixAclEntry(entry, setDefault));
   if (setDefault)
      setDefault_ = true;
   return Success();
}

Error PosixAcl::removeEntry(AclEntry& entry)
{
   PosixAclEntry& posixEntry = dynamic_cast<PosixAclEntry&>(entry);
   if (::acl_delete_entry(acl_, posixEntry.entry()) != 0)
      return systemError(errno, ERROR_LOCATION);
   return Success();
}

Error PosixAcl::apply()
{
   // calculate the new ACL's mask
   if (::acl_calc_mask(&acl_) != 0)
      return systemError(errno, ERROR_LOCATION);

   // set the ACL on the object itself
   if (::acl_set_file(path_.getAbsolutePath().c_str(), ACL_TYPE_ACCESS, acl_) != 0)
      return systemError(errno, ERROR_LOCATION);

   // if this is a directory, make the same ACL the default for any new content
   // created in the directory
   if (setDefault_ && path_.isDirectory() &&
       ::acl_set_file(path_.getAbsolutePath().c_str(), ACL_TYPE_DEFAULT, acl_) != 0)
      return systemError(errno, ERROR_LOCATION);

   return Success();
}

bool PosixAcl::hasGroupPermission(AclPermission permission)
{
   if (!groupPermsSet_)
     return false;

   return ::acl_get_perm(groupPerms_, PosixAclPermission(permission));
}

Error PosixAcl::addPermission(boost::shared_ptr<AclEntry> pEntry, AclPermission permission)
{
   return pEntry->addPermission(permission);
}

acl_t PosixAcl::acl() const
{
   return acl_;
}

// -----------------------------------------------------------------------------
// PosixAclProvider: POSIX compatible ACL provider
// -----------------------------------------------------------------------------

Error PosixAclProvider::getAcl(const FilePath &path, 
      boost::shared_ptr<Acl>* pAcl) const
{
   acl_t acl = { 0 };
   acl = ::acl_get_file(path.getAbsolutePath().c_str(), ACL_TYPE_ACCESS);
   if (acl == NULL)
      return systemError(errno, ERROR_LOCATION);
   pAcl->reset(new PosixAcl(acl, path));
   return Success();
}

/*
 * Reset the acls for a given path in a shared project. This is called when permissions
 * are changed on a file in a shared project, or for a newly uploaded file path.
 * When permissions are changed, nfs4 acls need to reset the permission mask on the parent
 * directory. On Posix this call is still made, but it will just reassert permissions that should
 * already be present.
 */
Error PosixAclProvider::resetAcl(const FilePath& path) const
{
   acl_t acl = { 0 };

   // When files are moved into a shared project, the acls need to be reset from the parent.
   // When permissions are changed for nfs4 acls, the mask needs to be recomputed.
   // Read the ACL from the parent directory, recompute the mask, and set it back on the file
   acl = ::acl_get_file(path.getParent().getAbsolutePath().c_str(), ACL_TYPE_ACCESS);
   if (acl == NULL)
      return systemError(errno, ERROR_LOCATION);
   if (::acl_calc_mask(&acl) != 0)
      return systemError(errno, ERROR_LOCATION);
   if (::acl_set_file(path.getAbsolutePath().c_str(), ACL_TYPE_ACCESS, acl) != 0)
      return systemError(errno, ERROR_LOCATION);
   return Success();
}

std::string PosixAclProvider::name() const
{
   return "nfsv3";
}

} // namespace acls
} // namespace server
} // namespace rstudio

