/*
 * SessionProjectSharing.hpp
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

#ifndef SESSION_PROJECTS_SHARING_HPP
#define SESSION_PROJECTS_SHARING_HPP

#define kProjectSharingSessionOption "enable-project-sharing"
#define kProjectEntryExt ".proj"
#define kProjectSharedDir "shared-projects"

// these macros obfuscate user IDs, with the goal of making it difficult to
// a) know that a number is a user ID (with UIDs near UID_MIN this is otherwise
//    obvious);
// b) twiddle a URL or other artifact to make it refer to a specific user, even
//    if you know their UID on the system
//
// the "magic numbers" 34117 and 22363 form a modular multiplicative inverse
// (many such pairs exist)
//
// *not* cryptographically secure
#define OBFUSCATE_USER_ID(x)  ((x * 34117) % 65535)
#define DEOBFUSCATE_USER_ID(x)  ((x * 22363) % 65535)

namespace rstudio {
namespace session {
namespace projects {


} // namespace projects
} // namesapce session
} // namespace rstudio

#endif // SESSION_PROJECTS_SHARING_HPP
