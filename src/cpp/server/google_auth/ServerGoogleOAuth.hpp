/*
 * ServerGoogleOAuth.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_GOOGLE_OAUTH_HPP
#define SERVER_GOOGLE_OAUTH_HPP

namespace core {
   class Error;
}

namespace server {
namespace google_auth {
namespace oauth {

bool isConfigured();

core::Error initialize();

} // namespace oauth
} // namespace google_auth
} // namespace server

#endif // SERVER_GOOGLE_OAUTH_HPP

