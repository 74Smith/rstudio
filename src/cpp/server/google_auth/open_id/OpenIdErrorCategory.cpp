/*
 * OpenIdErrorCategory.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "OpenIdErrorCategory.hpp"

#include <core/Error.hpp>
#include <core/http/URL.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace google_auth {
namespace open_id {

namespace {
   
class OpenIdErrorCategory : public boost::system::error_category
{
public:
   virtual const char * name() const;
   virtual std::string message( int ev ) const;
};
   
}

const boost::system::error_category& openIdCategory()
{
   static OpenIdErrorCategory openIdErrorCategoryConst ;
   return openIdErrorCategoryConst ;
}

const char * OpenIdErrorCategory::name() const
{
   return "openid" ;
}

std::string OpenIdErrorCategory::message( int ev ) const
{
   std::string message ;
   switch (ev)
   {
      case errc::Success:
         message = "Success";
         break;
         
      case errc::InvalidURL:
         message = "Invalid URL";
         break;
         
      case errc::InvalidProvider:
         message = "Invalid OpenId provider";
         break;
         
      case errc::ConnectionFailure:
         message = "Connection failure";
         break;
   
      case errc::InvalidServiceRequest:
         message = "Invalid service request";
         break;
      
      case errc::InvalidServiceResponse:
         message = "Invalid service response";
         break;
         
      case errc::UnsupportedAssociationType:
         message = "Unsupported association type";
         break;
         
      case errc::EncryptionError:
         message = "Encryption error";
         break;
         
      default:
         message = "Unknown error";
         break;
   }
   
   return message ;
}


Error invalidURLError(const http::URL& url, const ErrorLocation& location)
{
   Error error(errc::InvalidURL, location);
   error.addProperty("url", url.absoluteURL());
   return error;
}
   
Error connectionFailureError(int httpStatus, const ErrorLocation& location)
{
   Error error(errc::ConnectionFailure, location);
   error.addProperty("http-status", httpStatus);
   return error;
}
   
Error invalidServiceRequestError(const std::string errorCause,
                                 const ErrorLocation& location)
{
   Error error(errc::InvalidServiceRequest, location);
   error.addProperty("error-cause", errorCause);
   return error;
}

} // namespace open_id
} // namespace google_auth
} // namespace server
} // namespace rstudio

