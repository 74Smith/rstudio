/*
 * OpenIdErrorCategory.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_ERROR_CATEGORY_HPP
#define SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_ERROR_CATEGORY_HPP

#include <boost/system/error_code.hpp>

namespace server {
namespace addins {
namespace google_auth {
namespace open_id {
namespace errc {

enum errc_t
{
   Success = 0,
   InvalidURL = 1,
   InvalidProvider = 2,
   ConnectionFailure = 3,
   InvalidServiceRequest = 4,
   InvalidServiceResponse = 5,
   UnsupportedAssociationType = 6,
   EncryptionError = 7
};

} // namespace errc
} // namespace open_id
} // namespace google_auth
} // namespace addins
} // namespace server


namespace boost {
namespace system {
template <>
struct is_error_code_enum<server::addins::google_auth::open_id::errc::errc_t>
 { static const bool value = true; };
} // namespace system
} // namespace boost


#include <string>

#include <core/Error.hpp>

namespace core {
   namespace http {
      class URL;
   }
}

namespace server {
namespace addins {
namespace google_auth {
namespace open_id {

const boost::system::error_category& openIdCategory() ;

namespace errc {
      
inline boost::system::error_code make_error_code( errc_t e )
{
   return boost::system::error_code( e, openIdCategory() );
}

inline boost::system::error_condition make_error_condition( errc_t e )
{
   return boost::system::error_condition( e, openIdCategory() );
}
      
} // namespace errc

core::Error invalidURLError(const core::http::URL& url,
                            const core::ErrorLocation& location);
   
core::Error connectionFailureError(int httpStatus,
                                   const core::ErrorLocation& location);

core::Error invalidServiceRequestError(const std::string errorCause,
                                       const core::ErrorLocation& location);
   
} // namespace open_id
} // namespace google_auth
} // namespace addins
} // namespace server


#endif // SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_ERROR_CATEGORY_HPP


