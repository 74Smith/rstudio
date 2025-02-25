/*
 * AclsPosix.hpp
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

#ifndef SERVER_ACLS_POSIX_HPP
#define SERVER_ACLS_POSIX_HPP

#include "AclProvider.hpp"

#include <shared_core/FilePath.hpp>

#include <acl/libacl.h>

namespace rstudio {
namespace server {
namespace acls {

class PosixAclEntry : public AclEntry
{
public:
   PosixAclEntry(const acl_entry_t& source, const bool setDefault);
   ~PosixAclEntry();

   core::Error hasPermission(AclPermission permission, bool* pPresent);
   core::Error addPermission(AclPermission permission);
   core::Error removePermission(AclPermission permission);
   core::Error getUid(uid_t* pUid);

   acl_entry_t entry() const;
private:
   acl_entry_t entry_;
   acl_permset_t perms_;
   const bool setDefault_; // Should this entry also set default acls if it's a directory?
};

class PosixAcl : public Acl
{
public:
   PosixAcl(const acl_t& source, const core::FilePath& path);
   ~PosixAcl();

   core::Error createEntry(uid_t uid, boost::shared_ptr<AclEntry>* pEntry, const bool setDefault);
   core::Error getEntries(AclEntryList *pEntryList);
   core::Error removeEntry(AclEntry &entry);
   core::Error apply();
   bool hasGroupPermission(AclPermission permission);
   core::Error addPermission(boost::shared_ptr<AclEntry> pEntry, AclPermission permission);

   acl_t acl() const;
private:
   core::FilePath path_;
   acl_t acl_;
   bool setDefault_ = false; // True if any of the acl entries ask to also set the default acls
   acl_permset_t groupPerms_;  // group::.. line to retrieve the group mask
   bool groupPermsSet_ = false;
};

class PosixAclProvider : public AclProvider
{
public:
   core::Error getAcl(const core::FilePath& path, 
         boost::shared_ptr<Acl>* pAcl) const;
   core::Error resetAcl(const core::FilePath& path) const;
   std::string name() const;
};

} // namespace acls
} // namespace server
} // namespace rstudio

#endif 
