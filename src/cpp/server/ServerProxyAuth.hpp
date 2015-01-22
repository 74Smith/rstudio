/*
 * ServerProxyAuth.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_PROXY_AUTH_HPP
#define SERVER_PROXY_AUTH_HPP

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace proxy_auth {
   
core::Error initialize();

} // namespace proxy_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_PROXY_AUTH_HPP

