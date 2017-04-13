/*
 * AclsNfs4.hpp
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

#ifndef SERVER_ACLS_NFS4_HPP
#define SERVER_ACLS_NFS4_HPP

#include "AclProvider.hpp"
#include "nfs4.h"

class Nfs4AclEntry : public AclEntry
{
public:
   Nfs4AclEntry(nfs4_ace* source);

   Error hasPermission(AclPermission permission, bool* pPresent);
   Error addPermission(AclPermission permission);
   Error removePermission(AclPermission permission);
   Error getUid(uid_t* pUid);

   nfs4_ace* ace();
private:
   nfs4_ace* entry_;
};

class Nfs4Acl : public Acl
{
public:
   Nfs4Acl(const nfs4_acl& source);

   Error getEntries(AclEntryList *pEntryList);
   Error addEntry(AclEntry &entry);
   Error removeEntry(AclEntry &entry);
private:
   nfs4_acl acl_;
};

class Nfs4AclProvider : public AclProvider
{
public:
   Error createAcl(Acl* pAcl);
   Error getAcl(const char* path, Acl* pAcl);
   Error setAcl(const char* path, const Acl& acl);
};

#endif
