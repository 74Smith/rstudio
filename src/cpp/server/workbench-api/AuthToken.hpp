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
#include <vector>

#include <boost/date_time/posix_time/posix_time.hpp>
#include <boost/optional.hpp>

#include <shared_core/DateTime.hpp>

#include <core/http/AsyncConnection.hpp>

#include <shared_core/json/Json.hpp>
#include <shared_core/system/User.hpp>

using namespace rstudio::core;

namespace rstudio {

namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace external_api {

class AuthToken
{
public:
   AuthToken();
   virtual ~AuthToken();

   bool isAuthorized(const std::string& uri);
   static Error parseAuthToken(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, AuthToken* pAuthToken);
private:
   class Scope{
   public:
      enum status {UNAUTHORIZED, READ, WRITE};
      status version_;
      status sessionInfo_;
      status jobInfo_;
      status configurationInfo_;
      status environmentInfo_;
      status rPythonVersion_;
      status historicalInfo_;

      boost::optional<system::User> versionUser_;
      boost::optional<system::User> sessionInfoUser_;
      boost::optional<system::User> jobInfoUser_;
      boost::optional<system::User> configurationInfoUser_;
      boost::optional<system::User> environmentInfoUser_;
      boost::optional<system::User> rPythonVersionUser_;
      boost::optional<system::User> historicalInfoUser_;
   };
   
   std::string kid_;
   std::string alg_;
   std::string sub_;
   std::string aud_;
   std::string iss_;
   std::string iat_;
   std::string jti_;
   double exp_;

   std::vector<Scope> scopes_;  
};

} // namespace auth_api
} // namespace server
} // namespace rstudio

#endif
