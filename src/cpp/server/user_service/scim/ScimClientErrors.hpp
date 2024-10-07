/*
 * ScimClientErrors.hpp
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

#ifndef SCIM_CLIENT_ERRORS_HPP
#define SCIM_CLIENT_ERRORS_HPP

#include <boost/system/error_code.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace user_service {

class ScimClientErrorCategory : public boost::system::error_category
{
 public:
   const char* name() const noexcept override;
   std::string message(int ev) const override;
};

const boost::system::error_category& scimClientCategory();

namespace errc {

enum errc_t
{
   Success = 0,
   ScimParseError,
   UserServiceError,
   UnsupportedAuthProtocol,
   UserNotFoundError,
   TooManyUsersFoundError,
   UserMismatchError,
   MissingParamError,
};

} // namespace errc
} // namespace user_service
} // namespace server
} // namespace rstudio

namespace RSTUDIO_BOOST_NAMESPACE {
namespace system {
template <>
struct is_error_code_enum<rstudio::server::user_service::errc::errc_t>
{
   static const bool value = true;
};
} // namespace system
} // namespace boost

namespace rstudio {
namespace server {
namespace user_service {
namespace errc {

inline boost::system::error_code make_error_code(errc_t e)
{
   return boost::system::error_code(e, scimClientCategory());
}

inline boost::system::error_condition make_error_condition(errc_t e)
{
   return boost::system::error_condition(e, scimClientCategory());
}

} // namespace errc
} // namespace user_service
} // namespace server
} // namespace rstudio

#endif
