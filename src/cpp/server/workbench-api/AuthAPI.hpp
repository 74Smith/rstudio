/*
 * AuthAPI.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef AUTH_API
#define AUTH_API

#include <map>
#include <string>
#include <ctime>

#include <boost/date_time/posix_time/posix_time.hpp>

#include <shared_core/DateTime.hpp>

#include <core/http/AsyncConnection.hpp>

#include <shared_core/json/Json.hpp>

using namespace rstudio::core;

namespace rstudio {

namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace auth_api {

class Auth
{
public:
   Auth();
   virtual ~Auth();

   void setAuthToken(std::string token);
   const std::string& getAuthToken() const;

   bool isAuthorized(const std::string& uri);
   static Error createAuthToken(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, Auth* pAuthToken);
private:
   std::string authToken;
};

} // namespace auth_api
} // namespace server
} // namespace rstudio

#endif