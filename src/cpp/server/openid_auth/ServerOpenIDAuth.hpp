/*
 * ServerOpenIDAuth.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#ifndef SERVER_OPENID_AUTH_HPP
#define SERVER_OPENID_AUTH_HPP

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace openid_auth {
   
core::Error initialize();

} // namespace openid_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_OPENID_AUTH_HPP
