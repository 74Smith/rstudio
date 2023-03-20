/*
 * AclProvider.cpp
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

#include "AclProvider.hpp"
#include "AclsPosix.hpp"
#include "AclsNfs4.hpp"

#include <core/Log.hpp>

#include <acls/AclsConstants.hpp>

namespace rstudio {
namespace server {
namespace acls {

// supply default destructors
AclEntry::~AclEntry()
{
}

Acl::~Acl()
{
}

// instantiate an ACL provider of the correct type
core::Error createProvider(const std::string& version,
      const std::string& principalType,
      const std::string& domain, 
      boost::shared_ptr<AclProvider>* pProvider)
{
   // Use NFSv3 (POSIX-compatible) ACLs in the following circumstances:
   // 1. The caller has explicitly requested them (by setting nfs-acl-version=nfsv3), or
   // 2. No domain was supplied for username-style NFSv4 security principals
   if (version == kAclVersionNfsV3 || 
       (principalType == kAclPrincipalTypeUsername && domain.empty()))
   {
      if (version != kAclVersionNfsV3)
         LOG_DEBUG_MESSAGE("Using nfsv3 acls even with version: " + version + " because principalType is username and no domain was specified");
      else
         LOG_DEBUG_MESSAGE("Using nfsv3 acls");
      pProvider->reset(new PosixAclProvider());
   }
   else
   {
      LOG_DEBUG_MESSAGE("Using nfsv4 acls with nfs3/posix as backup");
      boost::shared_ptr<AclProvider> fallbackProvider{new PosixAclProvider()};
      pProvider->reset(new Nfs4AclProvider(principalType, domain, fallbackProvider));
   }
   return core::Success();
}

} // namespace acls
} // namespace server
} // namespace rstudio
