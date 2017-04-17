/*
 * AclProvider.hpp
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

enum AclPermission
{
   AclRead = 0,
   AclWrite,
   AclExecute
};

class AclEntry
{
public:
   virtual core::Error hasPermission(AclPermission permission, 
         bool* pPresent) = 0;
   virtual core::Error addPermission(AclPermission permission) = 0;
   virtual core::Error removePermission(AclPermission permission) = 0;
   virtual core::Error getUid(uid_t* pUid) = 0;
};

typedef std::vector<boost::shared_ptr<AclEntry> > AclEntryList;

class Acl
{
public:
   virtual core::Error createEntry(boost::shared_ptr<AclEntry>* pEntry) = 0;
   virtual core::Error getEntries(AclEntryList *pEntryList) = 0;
   virtual core::Error removeEntry(AclEntry &entry) = 0;
   virtual core::Error apply() = 0;
};

class AclProvider
{
public:
   virtual core::Error getAcl(const core::FilePath& path, 
         boost::shared_ptr<Acl>* pAcl) = 0;
};

} // namespace acls
} // namespace server
} // namespace rstudio

#endif 


