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


namespace server {
namespace activation {
   
bool expirationFilter(const core::http::Request& request,
                      core::http::Response* pResponse);

core::Error initialize();


} // namespace activation
} // namespace server

#endif // SERVER_ACTIVATION_HPP

