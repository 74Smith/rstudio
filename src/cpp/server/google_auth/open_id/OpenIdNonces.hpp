/*
 * OpenIdNonces.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_NONCES_HPP
#define SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_NONCES_HPP

#include <string>

namespace rstudio {
namespace server {
namespace google_auth {
namespace open_id {
   
void initializeNonceDatabase();

bool checkNonce(const std::string& scope, const std::string& value);

} // namespace open_id
} // namespace google_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_NONCES_HPP


