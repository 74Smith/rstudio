/*
 * ServerLoginPages.hpp
 *
 * Copyright (C) 2009-20 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SERVER_LOGIN_PAGES_HPP
#define SERVER_LOGIN_PAGES_HPP

#include <map>
#include <string>
#include <core/http/Request.hpp>

namespace rstudio {
namespace server {
   
const char * const kErrorParam = "error";
const char * const kErrorDisplay = "errorDisplay";
const char * const kErrorMessage = "errorMessage";

const char * const kLoginPageHtml = "loginPageHtml";

const char * const kAppUri = "appUri";

enum ErrorType 
{
   kErrorNone,
   kErrorInvalidLogin,
   kErrorServer,
   kErrorUserUnauthorized,
   kErrorUserLicenseLimitReached,
   kErrorUserLicenseSystemUnavailable,
   kErrorGoogleInvalid,
   kErrorGoogleCommunication,
   kErrorGoogleStatus,
   kErrorGoogleAuthResponse,
   kErrorSamlInvalid,
   kErrorSamlBadStatus,
   kErrorSamlNoUser,
   kErrorProxiedBadSignature,
};

void fillLoginFields(const core::http::Request& request,
                     std::map<std::string, std::string> *pVars);

std::string loginErrorMessage(ErrorType error);

} // namespace server
} // namespace rstudio

#endif
