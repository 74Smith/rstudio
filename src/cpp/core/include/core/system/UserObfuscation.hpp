/*
 * UserObfuscation.hpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef CORE_USER_OBFUSCATION_HPP
#define CORE_USER_OBFUSCATION_HPP

// these macros obfuscate user IDs, with the goal of making it difficult to
// a) know that a number is a user ID (with UIDs near UID_MIN this is otherwise
//    obvious);
// b) twiddle a URL or other artifact to make it refer to a specific user, even
//    if you know their UID on the system
//
// the "magic numbers" here form a modular multiplicative inverse
//
// *not* cryptographically secure
#ifdef RSTUDIO_SERVER
#define OBFUSCATE_USER_ID(x)    ((x * 228417) % 1048576)
#define DEOBFUSCATE_USER_ID(x)  ((x * 431041) % 1048576)
#else
#define OBFUSCATE_USER_ID(x)    (x)
#define DEOBFUSCATE_USER_ID(x)  (x)
#endif

#endif /* CORE_USER_OBFUSCATION_HPP */
