/*
 * ServerActivation.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_ACTIVATION_HPP
#define SERVER_ACTIVATION_HPP

namespace core {
   class Error;
   namespace http {
      class Request;
      class Response;
   }
}

#include <core/json/JsonRpc.hpp>

namespace server {
namespace activation {
   
bool allowProductUsage();

bool expirationFilter(const core::http::Request& request,
                      core::http::Response* pResponse);

void handleInitMessagesRequest(const core::json::JsonRpcRequest& request,
                               core::json::JsonRpcResponse* pResponse);

core::Error initialize();


} // namespace activation
} // namespace server

#endif // SERVER_ACTIVATION_HPP

