/*
 * ActiveSession.hpp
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

#ifndef ACTIVE_SESSION_API
#define ACTIVE_SESSION_API
#include <core/http/AsyncConnection.hpp>
#include <shared_core/json/Json.hpp>

#include <core/r_util/RActiveSessions.hpp>

namespace rstudio {
namespace server {
namespace external_api {
namespace active_session{

void handleActiveSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

void handleV1ActiveSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

} // namespace active_session
} // namespace external_api
} // namespace server
} // namespace rstudio
#endif
