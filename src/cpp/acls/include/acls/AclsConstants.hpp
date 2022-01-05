/*
 * ServerAclsConstants.hpp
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

#ifndef SERVER_ACLS_CONSTANTS_HPP
#define SERVER_ACLS_CONSTANTS_HPP

#define kAclEndpoint "/acl"

// fields in ACL request objects; the ACL request has the following structure:
// operation           -- type of operation to perform
// request_uid  int    -- requesting user
// uids         int[]  -- UIDs to be given access (only for apply_acl)
// version             -- specific nfs acl version to use (nfsv3 or nfsv4)
// principal_type      -- nfsv4 security principal type to set; username or uid
// domain              -- nfsv4 domain of uids (only if NFSv4 ACLs are in use)
// objects      []     -- objects to give access to
// + object_type       -- type of object (see object types)
//   object_path       -- path of object

#define kAclOperation   "operation"
#define kAclOpResetMask "reset_mask"
#define kAclOpApplyAcl  "apply_acl"

#define kAclRequestUid    "request_uid"
#define kAclUids          "uids"
#define kAclDomain        "domain"
#define kAclVersion       "version"
#define kAclPrincipalType "principal_type"
#define kAclObjects       "objects"
#define kAclObjectType    "object_type"
#define kAclObjectPath    "object_path"
#define kAclUsernames     "usernames"

// objects on which we might set ACLs
#define kAclObjectTypeFile    "object_type_file"
#define kAclObjectTypeProject "object_type_project"

// ACL protocol version
#define kAclVersionNfsV3 "nfsv3"
#define kAclVersionNfsV4 "nfsv4"

// principal types for nfsv4
#define kAclPrincipalTypeUsername "username"
#define kAclPrincipalTypeUid      "uid"

// result fields
#define kAclResultSucceeded   "succeeded"
#define kAclResultErrorMsg    "error_message"
#define kAclResultFailedPaths "failed_paths"

#endif // SERVER_ACLS_CONSTANTS_HPP

