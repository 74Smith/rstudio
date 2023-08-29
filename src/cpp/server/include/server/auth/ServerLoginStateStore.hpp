/*
 * ServerLoginStateStore.hpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#ifndef SERVER_LOGINSTATE_STORE_HPP
#define SERVER_LOGINSTATE_STORE_HPP

#include <server_core/ServerDatabase.hpp>

namespace rstudio {
namespace server {
namespace auth {
namespace common {

// Store the given login state in the database and generate an new "state key"
// to accompany it. Login state cannot be verified after expiry.
core::Error storeLoginState(const std::string& appUri,
                            const bool staySignedIn,
                            const boost::posix_time::ptime& expiry,
                            std::string* pStateKey,
                            boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// Verify that the given "state key" corresponds to login state. State keys are
// single-use only, so this function will only report the key as valid once
// before deleting the underlying entry in the database.
core::Error verifyLoginState(const std::string& stateKey,
                             std::string* pAppUri,
                             bool* pStaySignedIn,
                             bool* pExists,
                             boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

} // namespace common
} // namespace auth
} // namespace server
} // namespace rstudio

#endif // SERVER_LOGINSTATE_STORE_HPP
