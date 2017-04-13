/*
 * AclsNfs4.cpp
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

#include <core/system/PosixUser.hpp>

#include "AclsNfs4.hpp"

namespace
{

int Nfs4AclPermission(AclPermission permission)
{
   switch(permission)
   {
      case AclRead:
         return NFS4_ACCESS_READ;
      case AclWrite:
         return NFS4_ACCESS_MODIFY;
      default:
      case AclExecute:
         return NFS4_ACCESS_EXECUTE;
   }
}

} // anonymous namespace

Nfs4AclEntry::Nfs4AclEntry(nfs4_ace* source)
{
   entry_ = source;
}

Error Nfs4AclEntry::hasPermission(AclPermission permission, bool* pPresent)
{
   *pPresent = Nfs4AclPermission(permission) & entry_->access_mask;
   return ERROR_SUCCESS;
}

Error Nfs4AclEntry::addPermission(AclPermission permission)
{
   entry_->access_mask |= Nfs4AclPermission(permission);
   return ERROR_SUCCESS;
}

Error Nfs4AclEntry::removePermission(AclPermission permission)
{
   entry_->access_mask &= ~Nfs4AclPermission(permission);
   return ERROR_SUCCESS;
}

Error Nfs4AclEntry::getUid(uid_t* pUid)
{
   // extract the user/principal name 
   std::string who(entry_->to);

   // if there's a domain specification, remove it so we can examine the
   // username itself
   size_t pos = who.find('@');
   if (pos != std::string::npos)
   {
      who = who.substr(pos);
   }

   // look up the user ID 
   core::system::user::User principal;
   error = core::system::user::userFromUsername(who, &principal);
   if (error) 
      return error;

   // return the user id
   *pUid = principal.userId;
   return ERROR_SUCCESS;
}


Nfs4Acl::Nfs4Acl(const nfs4_acl& source)
{
   acl_ = source;
}

Error Nfs4Acl::getEntries(AclEntryList *pEntryList)
{
   nfs_ace *pAce = ::nfs4_get_first_ace(&acl_);  
   while (pAce)
   {
      pEntryList->push_back(boost::make_shared<Nfs4AclEntry>(pAce));
      pAce = ::nfs4_get_next_ace(&pAce);
   }
   return ERROR_SUCCESS;
}

Error Nfs4Acl::addEntry(AclEntry &entry)
{
   // TODO: should we look for an existing entry to update instead?
   ::nfs4_append_ace(&acl_, entry.ace());
   return ERROR_SUCCESS;
}

Error Nfs4Acl::removeEntry(AclEntry &entry)
{
   ::nfs4_remove_ace(&acl_, entry.ace());
   return ERROR_SUCCESS;
}

Error Nfs4AclProvider::createAcl(boost::shared_ptr<Acl>* pAcl)
{
   // TODO: needs to work against directories
   pAcl->reset(boost::make_shared<Nfs4Acl>(::nfs4_new_acl(0 /*isdir*/)));
   return ERROR_SUCCESS;
}

Error Nfs4AclProvider::getAcl(const char* path, boost::shared_ptr<Acl>* pAcl)
{
   nfs4_acl* pPathAcl = ::nfs4_acl_for_path(path);
   if (pPathAcl == NULL)
      return systemError(errno, ERROR_LOCATION);
   pacl->reset(boost::make_shared<Nfs4Acl>(pPathAcl));
}

Error Nfs4AclProvider::setAcl(const char* path, const Acl& acl)
{
   ::nfs4_set_acl(path, acl);
}

