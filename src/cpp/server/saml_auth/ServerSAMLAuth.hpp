/*
 * ServerSAMLAuth.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_SAML_AUTH_HPP
#define SERVER_SAML_AUTH_HPP

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace saml_auth {
   
core::Error initialize();

} // namespace saml_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_SAML_AUTH_HPP
