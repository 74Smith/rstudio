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

namespace server {
namespace addins {
namespace google_auth {
namespace open_id {
   
void initializeNonceDatabase();

bool checkNonce(const std::string& scope, const std::string& value);

} // namespace open_id
} // namespace google_auth
} // namespace addins
} // namespace server

#endif // SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_NONCES_HPP


