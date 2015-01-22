/*
 * ServerGoogleAuth.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_GOOGLE_AUTH_HPP
#define SERVER_GOOGLE_AUTH_HPP

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace google_auth {
   
core::Error initialize();

} // namespace google_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_GOOGLE_AUTH_HPP

