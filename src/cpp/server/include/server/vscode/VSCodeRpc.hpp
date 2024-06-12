/*
 * VSCodeRpc.hpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#ifndef VSCODE_RPC_HPP
#define VSCODE_RPC_HPP

#include <boost/date_time/posix_time/posix_time.hpp>

#include <shared_core/Error.hpp>
#include <core/http/AsyncConnection.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace vscode {

   constexpr const char * kWriteSessionState = "/storage/vscode_session_state";

   void handleWriteStateRpc(const std::string& username,
                            boost::shared_ptr<core::http::AsyncConnection> pConnection);
} // namespace vscode
} // namespace server
} // namespace rstudio
#endif
