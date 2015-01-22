/*
 * OpenId.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_HPP
#define SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_HPP

#include <string>

#include <boost/function.hpp>
#include <boost/asio/io_service.hpp>

#include <core/http/Util.hpp>

#include "OpenIdAssociation.hpp"
#include "OpenIdErrorCategory.hpp"

namespace rstudio {
namespace core {   
   class Error;
   namespace http {
      class URL;
      class Request;
      class Response;
   }
}
}

namespace rstudio {
namespace server {
namespace google_auth {
namespace open_id {

typedef boost::function<void(const core::Error&)> ErrorHandler;
typedef boost::function<void(const core::http::URL&)> EndpointResponseHandler;

void endpointForOP(
      boost::asio::io_service& ioService,
      const core::http::URL& opIdentifierURL,
      const EndpointResponseHandler& responseHandler,
      const ErrorHandler& errorHandler);

typedef boost::function<void(const Association&)> AssociationResponseHandler;

void associationForEndpoint(
      boost::asio::io_service& ioService,
      const core::http::URL& endpointURL,
      const AssociationResponseHandler& responseHandler,
      const ErrorHandler& errorHandler);
     
enum CheckIdMode
{
   CheckIdImmediate,
   CheckIdSetup,
   CheckIdSetupForceLogin
};  
   
struct CheckIdParams
{
   std::string realm;
   std::string returnTo;
   std::string assocHandle;
};
   
void checkId(const core::http::URL& endpointURL,
             const core::http::URL& claimedId,
             CheckIdMode mode,
             const CheckIdParams& params,
             const core::http::Request& request,
             core::http::Response* pResponse);

typedef boost::function<void(bool)> ValidationResponseHandler;
 
void validatePositiveAssertion(
         boost::asio::io_service& ioService,
         const core::http::URL& endpointURL,
         const std::string& returnToURL,
         const core::http::Fields& authFields,
         const ValidationResponseHandler& responseHandler,
         const ErrorHandler& errorHandler);
   
void checkAuthentication(
         boost::asio::io_service& ioService,
         const core::http::URL& endpointURL,
         const core::http::Fields& authFields,
         const ValidationResponseHandler& responseHandler,
         const ErrorHandler& errorHandler);
   
struct AuthInfo
{
   std::string identity ;
   std::string email ;
};
   
core::Error extractAuthInfo(const core::http::Fields& authFields,
                            AuthInfo* pAuthInfo);
                             

std::string nsPrefix(const core::http::Fields& fields, const std::string& ns);

std::string nsValue(const core::http::Fields& fields,
                    const std::string& ns, 
                    const std::string& key);

core::Error initialize();
   
} // namespace open_id
} // namespace google_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_HPP


