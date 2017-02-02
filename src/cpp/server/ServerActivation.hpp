/*
 * ServerActivation.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#ifndef SERVER_ACTIVATION_HPP
#define SERVER_ACTIVATION_HPP

namespace rstudio {
namespace core {
   class Error;
   namespace http {
      class Request;
      class Response;
   }
}
}

#include <core/json/JsonRpc.hpp>

#include "ServerLicenseState.hpp"

namespace rstudio {
namespace server {
namespace activation {
   
bool allowProductUsage();

bool expirationFilter(const core::http::Request& request,
                      core::http::Response* pResponse);

void handleInitMessagesRequest(const core::json::JsonRpcRequest& request,
                               core::json::JsonRpcResponse* pResponse);

LicenseState parseLicenseState(const std::string& output);

core::Error initialize();


} // namespace activation
} // namespace server
} // namespace rstudio

#endif // SERVER_ACTIVATION_HPP

