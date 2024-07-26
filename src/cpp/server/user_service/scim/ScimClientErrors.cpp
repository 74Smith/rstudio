/*
 * ScimClientErrors.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "ScimClientErrors.hpp"

namespace rstudio {
namespace server {
namespace user_service {

const boost::system::error_category& scimClientCategory()
{
   static const ScimClientErrorCategory instance;
   return instance;
}

const char* ScimClientErrorCategory::name() const noexcept
{
   return "scimClient";
}

std::string ScimClientErrorCategory::message(int ev) const
{
   switch (static_cast<errc::errc_t>(ev))
   {
   case errc::Success:
      return "Success";
   case errc::ScimParseError:
      return "Unable to parse SCIM JSON reponse";
   case errc::UserServiceError:
      return "SCIM User Service returned an HTTP error";
   case errc::UnsupportedAuthProtocol:
      return "The auth protocol is not supported";
   case errc::UserNotFoundError:
      return "SCIM respones contains no user";
   case errc::TooManyUsersFoundError:
      return "SCIM response contains too many users";
   case errc::UserMismatchError:
      return "Returned user does not match requested user";
   case errc::MissingParamError:
      return "Parameter missing";
   default:
      return "Unknown error type";
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
