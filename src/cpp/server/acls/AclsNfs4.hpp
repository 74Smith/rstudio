/*
 * AclsNfs4.hpp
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

#ifndef SERVER_ACLS_NFS4_HPP
#define SERVER_ACLS_NFS4_HPP

#include "AclProvider.hpp"
#include "nfs4.h"

#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace server {
namespace acls {

class Nfs4AclEntry : public AclEntry
{
public:
   Nfs4AclEntry(const std::string& principalType, nfs4_ace* source, const bool setDefault);
   ~Nfs4AclEntry();

   core::Error hasPermission(AclPermission permission, bool* pPresent);
   core::Error addPermission(AclPermission permission);
   core::Error removePermission(AclPermission permission);
   core::Error getUid(uid_t* pUid);

   nfs4_ace* ace() const;
private:
   std::string principalType_;
   nfs4_ace* entry_;
   const bool setDefault_;
};

class Nfs4Acl : public Acl
{
public:
   Nfs4Acl(nfs4_acl* pSource, 
      const std::string& principalType,
      const std::string& domain, 
      const core::FilePath& path);
   ~Nfs4Acl();

   core::Error getEntries(AclEntryList *pEntryList);
   core::Error createEntry(uid_t uid, boost::shared_ptr<AclEntry>* pEntry, const bool setDefault);
   core::Error removeEntry(AclEntry &entry);
   core::Error apply();
   bool hasGroupPermission(AclPermission permission);
   core::Error addPermission(boost::shared_ptr<AclEntry> pEntry, AclPermission permission);

   nfs4_acl* acl() const;
private:
   void removeDeniedPermission(const std::string& who, AclPermission);

   std::string principalType_;
   std::string domain_;
   core::FilePath path_;
   nfs4_acl* acl_;
   bool setDefault_ = false; // True if any of the createEntry calls is made with setDefault=true for default acls
};

class Nfs4AclProvider : public AclProvider
{
public:
   Nfs4AclProvider(const std::string& principalType, const std::string& domain, boost::shared_ptr<AclProvider> fallbackProvider);
   core::Error getAcl(const core::FilePath& path, 
         boost::shared_ptr<Acl>* pAcl) const;
   core::Error resetAcl(const core::FilePath& path) const;
   std::string name() const;
private:
   std::string principalType_;
   std::string domain_;
   boost::shared_ptr<AclProvider> fallbackProvider_;
};

} // namespace acls
} // namespace server
} // namespace rstudio

#endif
