/*
 * WorkbenchApi.hpp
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

#ifndef WORKBENCH_API
#define WORKBENCH_API

#include <core/http/AsyncConnection.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/json/JsonRpc.hpp>

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace api {
  
core::Error initialize();

void sendRequestToWorkspaces(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                             const std::string& methodName,
                             const std::string& username,
                             const core::json::Object& forwardParams,
                             core::http::ResponseHandler responseHandler,
                             core::http::ErrorHandler errorHandler);

bool validateRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                     const std::string& username,
                     auth::api::Permission permission,
                     bool allowAuthCookie,
                     std::string* pAuthUser);

} // namespace api
} // namespace server
} // namespace rstudio

#endif
