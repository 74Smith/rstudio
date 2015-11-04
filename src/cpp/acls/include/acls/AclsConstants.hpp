/*
 * ServerAclsConstants.hpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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
#define kAclSocketPath "/tmp/rstudio-rserver/rserver-acl.socket"

// fields in ACL request objects; the ACL request has the following structure:
// request_uid  int    -- requesting user
// uids         int[]  -- UIDs to be given access
// objects      []     -- objects to give access to
// + object_type       -- type of object (see object types)
//   object_path       -- path of object

#define kAclOwnerUid   "owner_uid"
#define kAclRequestUid "request_uid"
#define kAclUids       "uids"
#define kAclObjects    "objects"
#define kAclObjectType "object_type"
#define kAclObjectPath "object_path"

// objects on which we might set ACLs
#define kAclObjectTypeFile    "object_type_file"
#define kAclObjectTypeProject "object_type_project"

// result fields
#define kAclResultSucceeded   "succeeded"
#define kAclResultErrorMsg    "error_message"
#define kAclResultFailedPaths "failed_paths"

#define kAclSharedSecretHeader "X-RS-ACL-Shared-Secret"
#define kAclSharedSecretEnvVar "RS_ACL_SHARED_SECRET"

#endif // SERVER_ACLS_CONSTANTS_HPP

