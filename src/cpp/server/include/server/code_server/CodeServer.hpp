/*
 * CodeServer.hpp
 *
 * Copyright (C) 2024 by RStudio, PBC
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

#ifndef SERVER_CODE_SERVER_HPP
#define SERVER_CODE_SERVER_HPP

#include <shared_core/Error.hpp>

#include <server/code_server/CodeServerDb.hpp>

namespace rstudio {
namespace server {
namespace code_server {

bool checkSessionTimeouts(const boost::posix_time::minutes& timeout, const code_server::Product product);

/**
 * Call [vscode|positron]::sendHeartbeatIfEnabled() instead of this function
 */
core::Error insertSessionHeartbeat(const std::string& sessionId,
                                   const std::string& username,
                                   code_server::Product product);

core::Error sessionPassword(const std::string& sessionId,
                            const std::string& username,
                            std::string* pPassword);

core::Error getProfileDirForUser(const core::system::User& user,
                                 const std::vector<core::FilePath>& directories,
                                 core::FilePath* pFilePath);

core::Error initialize();

} // namespace code_server
} // namespace server
} // namespace rstudio

#endif // SERVER_CODE_SERVER_HPP
