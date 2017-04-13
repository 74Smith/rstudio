/*
 * AclsPosix.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

namespace
{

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

PosixAclEntry::PosixAclEntry(const acl_entry_t& source):
   entry_(source);
{
   // eagerly fetch the permission set associated with the entry
   ::acl_get_permset(entry_, &perms_);
}

Error PosixAclEntry::hasPermission(AclPermission permission, bool* pPresent)
{
   int result = ::acl_get_perm(perms_, PosixAclPermission(permission));
   if (result == 1)
   {
      *pPresent = true;
      return ERROR_SUCCESS;
   }
   else if (result = 0)
   {
      *pPresent = false;
      return ERROR_SUCCESS;
   }
   return systemError(errno, ERROR_LOCATION);
}

Error PosixAclEntry::addPermission(AclPermission permission)
{
   if (::acl_add_perm(perms_, PosixAclPermission(permission)) != 0)
      return systemError(errno, ERROR_LOCATION);
   return ERROR_SUCCESS;
}

Error PosixAclEntry::removePermission(AclPermission permission)
{
   if (::acl_delete_entry(perms_, PosixAclPermission(permission)) != 0)
      return systemError(errno, ERROR_LOCATION);
   return ERROR_SUCCESS;
}

Error PosixAclEntry::getUid(uid_t* pUid)
{
   uid_t* pEntryUid = static_cast<uid_t*>(::acl_get_qualifier(entry));
   if (pEntryUid)
   {
      *pUid = *pEntryUid;
      return ERROR_SUCCESS;
   }
   return systemError(errno, ERROR_LOCATION);
}


PosixAcl::PosixAcl(const acl_t& source)
{
   acl_ = source;
}

Error PosixAcl::getEntries(AclEntryList *pEntryList)
{
   acl_entry_t entry = { 0 };
   int ok = ::acl_get_entry(acl, ACL_FIRST_ENTRY, &entry);
   while (ok == 1)
   {
      acl_tag_t entryTag;

      // we only care about user entries
      if (::acl_get_tag_type(entry, &entryTag) == 0 &&
          entryTag == ACL_USER)
      {
         pEntryList->push_back(boost::make_shared<PosixAclEntry>(entry));
      }

      // move on to next ACL entry
      ok = ::acl_get_entry(acl, ACL_NEXT_ENTRY, &entry);
   }
   return ERROR_SUCCESS;
}

Error PosixAcl::addEntry(AclEntry &entry)
{
   if (::acl_create_entry(&acl_, entry.entry()) != 0)
      return systemError(errno, ERROR_LOCATION);
   return ERROR_SUCCESS;
}

Error PosixAcl::removeEntry(AclEntry &entry)
{
   if (::acl_delete_entry(acl_, entry)) != 0)
      return systemError(errno, ERROR_LOCATION);
   return ERROR_SUCCESS;
}


Error PosixAclProvider::createAcl(boost::shared_ptr<Acl>* pAcl)
{
   acl_t acl = { 0 };
   pAcl.reset(new PosixAcl(acl));
   return ERROR_SUCCESS;
}

Error PosixAclProvider::getAcl(const char* path, Acl* pAcl)
{
   acl_t acl = { 0 };
   acl = ::acl_get_file(filePath, ACL_TYPE_ACCESS);
   if (acl == NULL)
      return systemError(errno, ERROR_LOCATION);
   return EROR_SUCCESS;
}

Error PosixAclProvider::setAcl(const char* path, const Acl& acl)
{
   if (::acl_set_file(filePath, ACL_TYPE_ACCESS, acl) != 0)
      return systemError(errno, ERROR_LOCATION);

   // TODO: repeat with ACL_TYPE_DEFAULT if a directory
}


