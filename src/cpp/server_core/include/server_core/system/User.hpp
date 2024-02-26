/*
 * User.hpp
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

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server_core {
namespace system {
namespace user {

#ifndef __APPLE__

// Need to expose these for unit tests
core::Error deleteUser(uint32_t uid);
core::Error deleteGroup(uint32_t gid);

core::Error createUser(const std::string& username,
                       uint32_t uid,
                       uint32_t gid,
                       const std::string& homeDir,
                       const std::string& shell,
                       bool overrideExisting = false);

core::Error createGroup(const std::string& groupname,
                        const uint32_t gid);

core::Error addUserToGroup(const std::string &username,
                           const uint32_t gid);

void closeUserLibrary();

#endif // !__APPLE__

} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
