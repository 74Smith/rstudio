/*
 * AclsNfs4.cpp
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

#include "AclsNfs4.hpp"

#include <boost/make_shared.hpp>
#include <boost/foreach.hpp>
#include <iostream>

#include <core/Log.hpp>
#include <core/system/PosixUser.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>

#include <acls/AclsConstants.hpp>


#include "libacl_nfs4.h"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace acls {

namespace {

// Use this for updating the access_mask to add a permission
int Nfs4AclPermissionWrite(AclPermission permission)
{
   switch(permission)
   {
      case AclRead:
         return NFS4_ACE_GENERIC_READ;
      case AclWrite:
         return NFS4_ACE_GENERIC_WRITE;
      default:
      case AclExecute:
         return NFS4_ACE_GENERIC_EXECUTE;
   }
}

// Use this for testing if a permission exists. It won't include
// the synchronize and other bits that can provide a false positive.
int Nfs4AclPermissionRead(AclPermission permission)
{
   switch(permission)
   {
      case AclRead:
         return NFS4_ACE_READ_DATA;
      case AclWrite:
         return NFS4_ACE_WRITE_DATA;
      default:
      case AclExecute:
         return NFS4_ACE_EXECUTE;
   }
}

} // anonymous namespace

// -----------------------------------------------------------------------------
// Nfs4AclEntry: NFSv4 ACL entry
// -----------------------------------------------------------------------------

Nfs4AclEntry::Nfs4AclEntry(const std::string& principalType,
                           nfs4_ace* source, const bool setDefault):
   principalType_(principalType),
   entry_(source),
   setDefault_(setDefault)
{
}

Nfs4AclEntry::~Nfs4AclEntry()
{
}

Error Nfs4AclEntry::hasPermission(AclPermission permission, bool* pPresent)
{
   *pPresent = Nfs4AclPermissionRead(permission) & entry_->access_mask;
   return Success();
}


Error Nfs4AclEntry::addPermission(AclPermission permission)
{
   entry_->access_mask |= Nfs4AclPermissionWrite(permission);
   return Success();
}

Error Nfs4AclEntry::removePermission(AclPermission permission)
{
   entry_->access_mask &= ~Nfs4AclPermissionWrite(permission);
   return Success();
}

Error Nfs4AclEntry::getUid(uid_t* pUid)
{
   // extract the user/principal name 
   std::string who(entry_->who);

   if (principalType_ == kAclPrincipalTypeUid)
   {
      // if using raw UIDs, attempt a plain string conversion
      auto result = core::safe_convert::stringTo<uid_t>(who);
      if (result)
      {
         // the string conversion was successful, so return the result. if it
         // failed, presumably this isn't a numerically formatted UID, so we'll
         // fall through to attempting to evaluate it as a username@domain
         // below.
         *pUid = *result;
         return Success();
      }
      else
         LOG_DEBUG_MESSAGE("Acl owner is not an integer with principalType=uid: " + who + " - trying username");
   }

   // if there's a domain specification, remove it so we can examine the
   // username itself
   size_t pos = who.find('@');
   if (pos != std::string::npos)
      who = who.substr(0, pos);

   // look up the user ID 
   core::system::User principal;
   Error error = core::system::User::getUserFromIdentifier(who, principal);
   if (error) 
   {
      LOG_DEBUG_MESSAGE("Error from getUserFromIdentifier with: " + who);
      error.addProperty("username", who);
      return error;
   }

   // return the user id
   *pUid = principal.getUserId();
   
   return Success();
}

nfs4_ace* Nfs4AclEntry::ace() const
{
   return entry_;
}

// -----------------------------------------------------------------------------
// Nfs4Acl: NFSv4 ACL 
// -----------------------------------------------------------------------------

Nfs4Acl::Nfs4Acl(nfs4_acl* pSource, 
      const std::string& principalType,
      const std::string& domain, 
      const core::FilePath& path):
      principalType_(principalType),
      domain_(domain),
      path_(path),
      acl_(pSource)
{
}

Nfs4Acl::~Nfs4Acl()
{
   ::nfs4_free_acl(acl_);
}

Error Nfs4Acl::getEntries(AclEntryList *pEntryList)
{
   nfs4_ace *pAce = ::nfs4_get_first_ace(acl_);
   while (pAce)
   {
      // we manage only entries which allow access to named users; ignore
      // the other ones
      if (pAce->type == NFS4_ACE_ACCESS_ALLOWED_ACE_TYPE &&
          pAce->whotype == NFS4_ACL_WHO_NAMED)
      {
         pEntryList->push_back(boost::make_shared<Nfs4AclEntry>(principalType_, pAce, false));
      }

      pAce = ::nfs4_get_next_ace(&pAce);
   }
   return Success();
}

// In my testing group permissions were not reliable using nfs4 so disabling
// this optimization. There's work to ensure the name servers can map the group
// ids apparently? It should just mean extra acls so that's a better failure mode
// than inaccessible files.
bool Nfs4Acl::hasGroupPermission(AclPermission perm)
{
   return false;
   // Look for the group mask: A:g:GROUP@rtncy.. to see the native permission for
   // the group.
/*
   nfs4_ace *pAce = ::nfs4_get_first_ace(acl_);
   while (pAce)
   {
      if (pAce->type == NFS4_ACE_ACCESS_ALLOWED_ACE_TYPE &&
          pAce->whotype == NFS4_ACL_WHO_GROUP)
      {
         return Nfs4AclPermissionRead(perm) & pAce->access_mask;
      }
      pAce = ::nfs4_get_next_ace(&pAce);
   }
   return false;
*/
}

Error Nfs4Acl::addPermission(boost::shared_ptr<AclEntry> pEntry, AclPermission permission)
{
   Error error = pEntry->addPermission(permission);

   boost::shared_ptr<Nfs4AclEntry> nfs4AclEntry = boost::dynamic_pointer_cast<Nfs4AclEntry>(pEntry);
   removeDeniedPermission(nfs4AclEntry->ace()->who, permission);
   return error;
}

// The D::<uid>::rwaD perms get added automatically when we add
// an opposite A::<uid>::xtcy so if later adding back a permisions for
// a user, need to remove them from any DENIED acl that exists for this user.
void Nfs4Acl::removeDeniedPermission(const std::string& who, AclPermission permission)
{
   nfs4_ace *pAce = ::nfs4_get_first_ace(acl_);
   while (pAce)
   {
      if (pAce->type == NFS4_ACE_ACCESS_DENIED_ACE_TYPE &&
          pAce->whotype == NFS4_ACL_WHO_NAMED && pAce->who == who)
      {
         pAce->access_mask &= ~Nfs4AclPermissionWrite(permission);
         break;
      }
      pAce = ::nfs4_get_next_ace(&pAce);
   }
}

Error Nfs4Acl::createEntry(uid_t uid, boost::shared_ptr<AclEntry>* pEntry, const bool setDefault)
{
   // CONSIDER: should we check for an existing entry to update?
   
   std::string principalName;

   if (principalType_ == kAclPrincipalTypeUid)
   {
      // if the security principal type is UIDs, just write the raw user ID as
      // the principal
      principalName = core::safe_convert::numberToString(uid);
   }
   else
   {
      // look up the user we're creating an entry for
      core::system::User principal;
      Error error = core::system::User::getUserFromIdentifier(uid, principal);
      if (error)
         return error;

      // build up the principal string
      principalName = principal.getUsername();
      if (!domain_.empty())
         principalName += std::string("@") + domain_;
   }
   
   // create a blank entry
   nfs4_ace* pAce = ::nfs4_new_ace(path_.isDirectory() ? 1 : 0, 
         NFS4_ACE_ACCESS_ALLOWED_ACE_TYPE,
         path_.isDirectory() && setDefault ?
            NFS4_ACE_FILE_INHERIT_ACE | NFS4_ACE_DIRECTORY_INHERIT_ACE : 0,
         0, /* access mask */
         NFS4_ACL_WHO_NAMED,
         const_cast<char*>(principalName.c_str()));
   if (!pAce)
      return systemError(errno, ERROR_LOCATION);

   // append to this ACL
   if (::nfs4_insert_ace_at(acl_, pAce, 1) != 0)
      return systemError(errno, ERROR_LOCATION);

   if (setDefault)
      setDefault_ = setDefault;

   // return the entry
   pEntry->reset(new Nfs4AclEntry(principalType_, pAce, setDefault));
   return Success();
}

Error Nfs4Acl::removeEntry(AclEntry &entry)
{
   Nfs4AclEntry nfs4Entry = dynamic_cast<Nfs4AclEntry&>(entry);
   if (::nfs4_remove_ace(acl_, nfs4Entry.ace()) != 0)
      return systemError(errno, ERROR_LOCATION);
   return Success();
}

nfs4_acl* Nfs4Acl::acl() const
{
   return acl_;
}

Error Nfs4Acl::apply()
{
   // If this ACL is for a directory, prepend an entry for the owner giving them full permissions.
   // This is necessary because on many NFSv4 implementations, adding any entries with
   // NFS4_ACE_FILE_INHERIT_ACE or NFS4_ACE_DIRECTORY_INHERIT_ACE flags for other users results in a
   // Deny ACL with those same flags being generated for the owner (under the presumption that the
   // intent is to give those rights *only* to the other users, to the exclusion of the owner).
   if (path_.isDirectory() && setDefault_)
   {
      nfs4_ace* pNewAce = ::nfs4_new_ace(1, // 1 = directory
            NFS4_ACE_ACCESS_ALLOWED_ACE_TYPE,
            NFS4_ACE_FILE_INHERIT_ACE | NFS4_ACE_DIRECTORY_INHERIT_ACE,
            NFS4_ACE_MASK_ALL,
            NFS4_ACL_WHO_OWNER,
            nullptr /* principal will be filled in as OWNER@ by acl_nfs4_set_who */);
      ::nfs4_insert_ace_at(acl_, pNewAce, 1);
   }

   if (::nfs4_set_acl(acl_, path_.getAbsolutePath().c_str()) != 0)
      return systemError(errno, ERROR_LOCATION);
   return Success();
}


// -----------------------------------------------------------------------------
// Nfs4AclProvider: NFSv4 ACL provider
// -----------------------------------------------------------------------------

Nfs4AclProvider::Nfs4AclProvider(const std::string& principalType,
                                 const std::string& domain,
                                 boost::shared_ptr<AclProvider> fallbackProvider):
      principalType_(principalType),
      domain_(domain),
      fallbackProvider_(fallbackProvider)
{
}

Error Nfs4AclProvider::getAcl(const core::FilePath &path, 
      boost::shared_ptr<Acl>* pAcl) const
{
   nfs4_acl* pPathAcl = ::nfs4_acl_for_path(path.getAbsolutePath().c_str());
   if (pPathAcl == NULL)
   {
      int savedErrno = errno;
      Error fbError = fallbackProvider_->getAcl(path, pAcl);
      if (fbError)
      {
         LOG_DEBUG_MESSAGE("Both nfs4 and nfs3 acls failed for path: " + path.getAbsolutePath());
         return systemError(savedErrno, ERROR_LOCATION);
      }
      LOG_DEBUG_MESSAGE("Using nfs3 acls for path: " + path.getAbsolutePath() + " after nfs4 acls failed with errno: " + std::to_string(savedErrno));

      return fbError;
   }
   pAcl->reset(new Nfs4Acl(pPathAcl, principalType_, domain_, path));
   return Success();
}

Error Nfs4AclProvider::resetAcl(const core::FilePath& path) const
{
   // when a file on NFSv4 has its permissions manipulated via mode bits, it
   // loses its entire ACL. this differs from the POSIX ACL behavior, in which
   // the ACL is preserved but its mask is reset to neuter it. 

   // when a file is moved on the same filesystem, neither nfs4 nor posix will update the acls so they also need
   // to be reset in that situation from the parent directory.
   //
   // the outline of what we need to do to correct this behavior is as follows:
   //
   // 1. determine the list of users that were in the ACL (from the
   //    parent directory's ACL)
   // 2. use the file's new mode bits to write a new ACL
   Error error;
   
   // extract parent dir's ACL
   nfs4_acl* pAcl = ::nfs4_acl_for_path(path.getParent().getAbsolutePath().c_str());
   if (pAcl == NULL)
   {
      int savedErrno = errno;
      Error fbError = fallbackProvider_->resetAcl(path);
      if (fbError)
         return systemError(savedErrno, ERROR_LOCATION);
      return fbError;
   }

   // iterate through all the entries and find all the named users
   std::vector<std::string> principals;
   nfs4_ace *pAce = ::nfs4_get_first_ace(pAcl);  
   u_int32_t mask = 0;
   while (pAce)
   {
      if (pAce->type == NFS4_ACE_ACCESS_ALLOWED_ACE_TYPE &&
          pAce->whotype == NFS4_ACL_WHO_NAMED)
      {
         // remember this principal so we can add them to the ACL later
         principals.push_back(pAce->who);
      }
      else if (pAce->type == NFS4_ACE_ACCESS_ALLOWED_ACE_TYPE &&
               pAce->whotype == NFS4_ACL_WHO_OWNER)
      {
         // copy the owner's access mask
         mask = pAce->access_mask;
      }
      pAce = ::nfs4_get_next_ace(&pAce);
   }

   // now get the ACL for the file to be reset
   ::nfs4_free_acl(pAcl);
   pAcl = ::nfs4_acl_for_path(path.getAbsolutePath().c_str());
   if (pAcl == NULL)
      return systemError(errno, ERROR_LOCATION);

   // remove the change-ownership bit from the access mask if present 
   // (this is the only bit we don't want to inherit)
   mask &= ~NFS4_ACE_WRITE_OWNER;

   // create entries for each principal, copying the owner's access mask
   BOOST_FOREACH(const std::string& principal, principals)
   {
      nfs4_ace* pNewAce = ::nfs4_new_ace(path.isDirectory() ? 1 : 0, 
            NFS4_ACE_ACCESS_ALLOWED_ACE_TYPE,
            path.isDirectory() ?
               NFS4_ACE_FILE_INHERIT_ACE | NFS4_ACE_DIRECTORY_INHERIT_ACE : 0,
            mask,
            NFS4_ACL_WHO_NAMED,
            const_cast<char*>(principal.c_str()));
      ::nfs4_insert_ace_at(pAcl, pNewAce, 1);
   }

   // apply the new ACL
   if (::nfs4_set_acl(pAcl, path.getAbsolutePath().c_str()) != 0)
      error = systemError(errno, ERROR_LOCATION);

   // clean up
   ::nfs4_free_acl(pAcl);
   return error;
}

std::string Nfs4AclProvider::name() const
{
   return "nfsv4";
}

} // namespace acls
} // namespace server
} // namespace rstudio

