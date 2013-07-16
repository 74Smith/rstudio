/*
 * ServerGoogleAuth.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_GOOGLE_AUTH_HPP
#define SERVER_GOOGLE_AUTH_HPP

namespace core {
   class Error;
}

namespace server {
namespace google_auth {
   
core::Error initialize();

} // namespace google_auth
} // namespace server

#endif // SERVER_GOOGLE_AUTH_HPP

