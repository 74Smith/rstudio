/*
 * AclProvider.hpp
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

#ifndef SERVER_ACLS_PROVIDER_HPP
#define SERVER_ACLS_PROVIDER_HPP

#include <boost/shared_ptr.hpp>

#include <sys/types.h>
#include <vector>

namespace rstudio {
   namespace core {
      class Error;
      class FilePath;
   }
}

namespace rstudio {
namespace server {
namespace acls {

/* An AclProvider is an abstraction that provides the ability to interact with
 * access control lists on a filesystem.  It has implementations for POSIX 
 * compatible ACLs and NFSv4 ACLs. All ACL operations and flags should be
 * generic/implementation-agnstic here.  */

// Represents permissions user can have in an ACL
enum AclPermission
{
   AclRead = 0,
   AclWrite,
   AclExecute
};

// Represents a single entry in an ACL
class AclEntry
{
public:
   virtual ~AclEntry();
   virtual core::Error hasPermission(AclPermission permission, 
         bool* pPresent) = 0;
   virtual core::Error addPermission(AclPermission permission) = 0;
   virtual core::Error removePermission(AclPermission permission) = 0;
   virtual core::Error getUid(uid_t* pUid) = 0;
};

// Represents a list of existing ACL entries
typedef std::vector<boost::shared_ptr<AclEntry> > AclEntryList;

// Represents an ACL on a specific file
class Acl
{
public:
   virtual ~Acl();
   virtual core::Error createEntry(uid_t uid, boost::shared_ptr<AclEntry>* pEntry, const bool setDefault) = 0;
   virtual core::Error getEntries(AclEntryList *pEntryList) = 0;
   virtual core::Error removeEntry(AclEntry &entry) = 0;
   virtual core::Error apply() = 0;
   virtual bool hasGroupPermission(AclPermission permission) = 0;
   virtual core::Error addPermission(boost::shared_ptr<AclEntry> pEntry, AclPermission permission) = 0;
};

// Represents a provider that can extract an ACL from a file
class AclProvider
{
public:
   virtual core::Error getAcl(const core::FilePath& path, 
         boost::shared_ptr<Acl>* pAcl) const = 0;
   virtual core::Error resetAcl(const core::FilePath& path) const = 0;
   virtual std::string name() const = 0;
};

// Creates an ACL provider; always creates an NFSv4 provider if given a
// non-empty domain
core::Error createProvider(const std::string& version,
      const std::string& principalType,
      const std::string& domain, 
      boost::shared_ptr<AclProvider>* pProvider);

} // namespace acls
} // namespace server
} // namespace rstudio

#endif 


