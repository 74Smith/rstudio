/*
 * MkCookieMain.cpp
 *
 * Copyright (C) 2018 by RStudio, PBC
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

#include <core/http/Cookie.hpp>
#include <core/http/AuthCookies.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/http/Request.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/PosixSystem.hpp>

using namespace rstudio::core;
using namespace system;

int main(int argc, char** argv)
{
   log::setProgramId("mkcookie");
   initializeStderrLog("mkcookie", log::LogLevel::INFO);

   if (argc < 2)
      return exitFailure("No user-id specified", ERROR_LOCATION);

   if (!realUserIsRoot())
   {
      // strongly recommend root privilege, otherwise secure-cookie-key might be misread
      // or fail to initialize completely
      LOG_WARNING_MESSAGE("mkcookie should be run as root. Without privilege, the cookie "
                          "may be read incorrectly, or fail to initialize. Only run without root "
                          "if you really know what you're doing!");
   }

   Error error = http::secure_cookie::initialize();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   // Default expiry time of 7 days.
   std::string userId = argv[1];
   int expireHours = (argc > 2) ? (safe_convert::stringTo(argv[2], 1)) : (24 * 7);

   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie(kUserIdCookie, userId, http::Request(),
                                                  boost::posix_time::time_duration(expireHours, 0, 0, 0),
                                                  "/", false, false, false);

   std::string cookieValue = authCookie.cookieHeaderValue();

   // trim off excess fields on the cookie output that are not needed (path, HttpOnly)
   size_t endPos = cookieValue.find(';');
   if (endPos != std::string::npos)
      cookieValue = cookieValue.substr(0, endPos + 1);

   std::cout << cookieValue << std::endl;
}
