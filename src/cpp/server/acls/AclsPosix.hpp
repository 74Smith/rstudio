/*
 * AclsPosix.hpp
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

#ifndef SERVER_ACLS_POSIX_HPP
#define SERVER_ACLS_POSIX_HPP

#include "AclProvider.hpp"

#include <acl/libacl.h>

class PosixAclEntry : public AclEntry
{
public:
   PosixAclEntry(const acl_entry_t& source);

   Error hasPermission(AclPermission permission, bool* pPresent);
   Error addPermission(AclPermission permission);
   Error removePermission(AclPermission permission);
   Error getUid(uid_t* pUid);

   acl_entry_t entry();
private:
   acl_entry_t entry_;
   acl_permset_t perms_;
};

class PosixAcl : public Acl
{
public:
   PosixAcl(const acl_t& source);

   Error getEntries(AclEntryList *pEntryList);
   Error addEntry(AclEntry &entry);
   Error removeEntry(AclEntry &entry);
private:
   acl_t acl_;
};

class PosixAclProvider : public AclProvider
{
public:
   Error createAcl(Acl* pAcl);
   Error getAcl(const char* path, Acl* pAcl);
   Error setAcl(const char* path, const Acl& acl);
};

#endif 
