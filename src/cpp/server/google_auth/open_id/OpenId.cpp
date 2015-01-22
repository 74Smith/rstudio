/*
 * OpenId.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "OpenId.hpp"

#include <boost/regex.hpp>
#include <boost/tokenizer.hpp>

#include <core/Log.hpp>

#include <core/http/URL.hpp>
#include <core/http/Response.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <core/system/Crypto.hpp>

#include "OpenIdUtil.hpp"
#include "OpenIdNonces.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace google_auth {
namespace open_id {
   
namespace {

void endpointResponseHandler(
      const EndpointResponseHandler& originalResponseHandler,
      const ErrorHandler& originalErrorHandler,
      const http::URL& opIdentifierURL,
      const http::Response& response)
{
   // extract the endpoint URL
   boost::regex re(".*<URI>(.*)<\\/URI>.*");
   boost::cmatch matches ;
   if (!boost::regex_match(response.body().c_str(), matches, re))
   {
      originalErrorHandler(Error(errc::InvalidServiceResponse, ERROR_LOCATION));
      return;
   }

   // validate the endpoint URL
   http::URL endpointURL = http::URL(matches[1]);
   if (!endpointURL.isValid())
   {
      originalErrorHandler(invalidURLError(endpointURL, ERROR_LOCATION));
      return;
   }

   // determine the expiration (default is now)
   using namespace boost::posix_time;
   ptime expiresAt = boost::posix_time::second_clock::universal_time() ;
   std::string cacheControl = response.headerValue("Cache-Control");
   if (!cacheControl.empty())
   {
      // search for max-age
      boost::regex maxAgeRegx(".*max-age=([0-9]+[0-9]*).*");
      boost::smatch match;
      if (regex_match(cacheControl, match, maxAgeRegx))
      {
         int expiresSec = boost::lexical_cast<int>(match[1]);
         expiresAt += seconds(expiresSec);
      }
   }

   // add the discovered endpoint to the cache
   endpointCache().add(opIdentifierURL, Endpoint(endpointURL, expiresAt));

   // return the url
   originalResponseHandler(endpointURL);
}

void endpointErrorHandler(
      const ErrorHandler& originalErrorHandler,
      const http::URL& opIdentifierURL,
      const Error& error)
{
   // automatically invalidate the cached endpoint url if we get
   // an error communicating with it
   endpointCache().remove(opIdentifierURL);

   // propagate error
   originalErrorHandler(error);
}


} // anonymous namespace

void endpointForOP(
         boost::asio::io_service& ioService,
         const http::URL& opIdentifierURL,
         const EndpointResponseHandler& responseHandler,
         const ErrorHandler& errorHandler)
{
   // ensure target url is valid
   if (!opIdentifierURL.isValid())
   {
      errorHandler(invalidURLError(opIdentifierURL, ERROR_LOCATION));
      return;
   }
   
   // check the cache
   Endpoint endpoint ;
   if ( endpointCache().lookup(opIdentifierURL, &endpoint) )
   {
      responseHandler(endpoint.url());
      return;
   }

   // create async ssl client
   boost::shared_ptr<http::TcpIpAsyncClientSsl> pClient(
               new http::TcpIpAsyncClientSsl(ioService,
                                             opIdentifierURL.host(),
                                             "https",
                                             true));

   // form endpoint request
   http::Request& request = pClient->request() ;
   request.setMethod("GET");
   request.setUri(opIdentifierURL.path());
   request.setHeader("Host", opIdentifierURL.host());
   request.setHeader("Accept", "application/xrds+xml");

   // execute
   pClient->execute(boost::bind(endpointResponseHandler,
                                responseHandler,
                                errorHandler,
                                opIdentifierURL,
                                _1),
                    boost::bind(endpointErrorHandler,
                                errorHandler,
                                opIdentifierURL,
                                _1));
}

namespace {

void associationResponseHandler(
       const AssociationResponseHandler& originalResponseHandler,
       const ErrorHandler& originalErrorHandler,
       const http::URL& endpointURL,
       const http::Response& response)
{
   // parse out the fields
   http::Fields responseFields;
   extractKeyValueMessage(response.body(), &responseFields);

   // check for an error
   std::string errorCode = http::util::fieldValue(responseFields, "error_code");
   if (!errorCode.empty())
   {
      // NOTE: to date we have not observed that the Google endpoint returns
      // this error condition (e.g. if you pass a bogus assoc_type it returns
      // 400 bad request).

      Error error(errc::UnsupportedAssociationType, ERROR_LOCATION);

      using namespace http::util;

      std::string errorMsg = fieldValue(responseFields, "error");
      if (!errorMsg.empty())
         error.addProperty("error", errorMsg);

      std::string sessionType = fieldValue(responseFields, "session_type");
      if (!sessionType.empty())
         error.addProperty("session_type", sessionType);

      std::string assocType = fieldValue(responseFields, "assoc_type");
      if (!assocType.empty())
         error.addProperty("assoc_type", assocType);

      originalErrorHandler(error);
      return;
   }

   // parse out fields into Association structure
   std::string sessionType;
   std::string assocType;
   std::string assocHandle;
   using namespace boost::posix_time;
   ptime expiresAt;
   std::string macKey;

   for (http::Fields::const_iterator it = responseFields.begin();
        it != responseFields.end();
        ++it)
   {
      if (it->first == "session_type")
         sessionType = it->second ;
      else if (it->first == "assoc_type")
         assocType = it->second ;
      else if (it->first == "assoc_handle")
         assocHandle = it->second ;
      else if (it->first == "expires_in")
      {
         int expiresSec = boost::lexical_cast<int>(it->second);
         expiresAt = second_clock::universal_time() + seconds(expiresSec);
      }
      else if (it->first == "mac_key")
      {
         macKey = it->second;
      }
   }

   // validate that we got all of the fields
   Error error;
   if (sessionType.empty())
      error = Error(errc::InvalidServiceResponse, ERROR_LOCATION);
   else if (assocType.empty())
      error = Error(errc::InvalidServiceResponse, ERROR_LOCATION);
   else if (assocHandle.empty())
      error = Error(errc::InvalidServiceResponse, ERROR_LOCATION);
   else if (expiresAt.is_not_a_date_time())
      error = Error(errc::InvalidServiceResponse, ERROR_LOCATION);
   else if (macKey.empty())
      error = Error(errc::InvalidServiceResponse, ERROR_LOCATION);

   // return error if we had one
   if (error)
   {
      originalErrorHandler(error);
      return;
   }

   // create the association
   Association association(sessionType,
                           assocType,
                           assocHandle,
                           macKey,
                           expiresAt);

   // add it to the cache
   associationCache().add(endpointURL, association);

   // return it
   originalResponseHandler(association);
}


} // anonymous namespace
   
void associationForEndpoint(
      boost::asio::io_service& ioService,
      const core::http::URL& endpointURL,
      const AssociationResponseHandler& responseHandler,
      const ErrorHandler& errorHandler)
{
   // ensure endpoint url is valid
   if (!endpointURL.isValid())
   {
      errorHandler(invalidURLError(endpointURL, ERROR_LOCATION));
      return;
   }
   
   // check the cache for an adequantely fresh association (the time duration
   // we specify here should be long enough to allow the full auth check
   // + op_resposne to occur)
   Association association;
   using namespace boost::posix_time;
   time_duration requiredFreshness = minutes(5);
   if ( associationCache().lookup(endpointURL, 
                                  requiredFreshness,
                                  &association) )
   {
      responseHandler(association);
      return;
   }

   // create async ssl client
   boost::shared_ptr<http::TcpIpAsyncClientSsl> pClient(
               new http::TcpIpAsyncClientSsl(ioService,
                                             endpointURL.host(),
                                             "https",
                                             true));

   // build request
   http::Request& request = pClient->request();

   // form data
   http::Fields fields ;
   fields.push_back(std::make_pair("openid.ns", 
                                   "http://specs.openid.net/auth/2.0"));
   fields.push_back(std::make_pair("openid.mode", "associate"));
   fields.push_back(std::make_pair("openid.session_type", "no-encryption"));
   fields.push_back(std::make_pair("openid.assoc_type", "HMAC-SHA1"));
   std::string formData ;
   http::util::buildQueryString(fields, &formData);
   
   // request
   request.setMethod("POST");
   request.setUri(endpointURL.path());
   request.setHeader("Host", endpointURL.host());
   request.setHeader("Accept", "*/*");
   request.setContentType("application/x-www-form-urlencoded");
   request.setBody(formData);

   // execute request
   pClient->execute(boost::bind(associationResponseHandler,
                                responseHandler,
                                errorHandler,
                                endpointURL,
                                _1),
                    boost::bind(errorHandler, _1));
}

void checkId(const http::URL& endpointURL,
             const http::URL& claimedId,
             CheckIdMode mode,
             const CheckIdParams& params,
             const http::Request& request,
             http::Response* pResponse)
{
   // prepare request fields
   // see docs at: http://code.google.com/apis/accounts/docs/OpenID.html
   http::Fields fields ;
   
   // base ns
   fields.push_back(std::make_pair("openid.ns", 
                                   "http://specs.openid.net/auth/2.0"));
   
   // set identity
   std::string id = "http://specs.openid.net/auth/2.0/identifier_select";
   if (!claimedId.empty())
      id = claimedId.absoluteURL();
   fields.push_back(std::make_pair("openid.claimed_id", id));
   fields.push_back(std::make_pair("openid.identity", id));
   
   // realm and return-to callback
   fields.push_back(std::make_pair("openid.return_to", params.returnTo));
   fields.push_back(std::make_pair("openid.realm", params.realm));
   
   // set openid.mode
   std::string modeName ;
   switch(mode)
   {
      case CheckIdImmediate:
         modeName = "checkid_immediate";
         break;
      case CheckIdSetup:
      case CheckIdSetupForceLogin:
         modeName = "checkid_setup";
         break;
   }
   fields.push_back(std::make_pair("openid.mode", modeName));
   
   // add assoc handle if we have one
   if (!params.assocHandle.empty())
   {
      fields.push_back(std::make_pair("openid.assoc_handle",
                                      params.assocHandle));
   }
   
   // check whether the user has a session active for immediate requests
   if (mode == CheckIdImmediate)
   {
      fields.push_back(std::make_pair(
                          "openid.ns.ui",
                          "http://specs.openid.net/extensions/ui/1.0"));
      fields.push_back(std::make_pair("openid.ui.mode", "x-has-session"));
   }
   
   // if requested, force sign-in for setup requests
   if (mode == CheckIdSetupForceLogin)
   {
      fields.push_back(std::make_pair(
                          "openid.ns.pape",
                          "http://specs.openid.net/extensions/pape/1.0"));
      fields.push_back(std::make_pair("openid.pape.max_auth_age", "0"));                           
   }
   
   // request email address
   fields.push_back(std::make_pair("openid.ns.ax", 
                                   "http://openid.net/srv/ax/1.0"));
   fields.push_back(std::make_pair("openid.ax.mode", "fetch_request"));
   fields.push_back(std::make_pair("openid.ax.type.email",
                                   "http://axschema.org/contact/email"));
   fields.push_back(std::make_pair("openid.ax.required", "email"));
      
   // build query string
   std::string queryString ;
   http::util::buildQueryString(fields, &queryString);
   
   // build url and issue redirect to it
   std::string checkIdSetupURL = endpointURL.absoluteURL();
   if (checkIdSetupURL.find("?") == std::string::npos)
      checkIdSetupURL += "?";
   else
      checkIdSetupURL += "&";
   checkIdSetupURL += queryString;
   pResponse->setMovedTemporarily(request, checkIdSetupURL);
}
   
void validatePositiveAssertion(
         boost::asio::io_service& ioService,
         const core::http::URL& endpointURL,
         const std::string& returnToURL,
         const http::Fields& authFields,
         const ValidationResponseHandler& responseHandler,
         const ErrorHandler& errorHandler)
{
   // verify return_to
   using namespace http::util;
   std::string receivedReturnToURL = fieldValue(authFields, "openid.return_to");
   if ((receivedReturnToURL != returnToURL) &&
       (http::util::urlDecode(receivedReturnToURL) !=
        http::util::urlDecode(returnToURL)))
   {
      LOG_WARNING_MESSAGE("invalid assertion return_to url: " + 
                          receivedReturnToURL);
      responseHandler(false);
      return;
   }
   
   // verify discovered information (for now just endpoint url but should
   // also verify other discovered info)
   std::string opEndpoint = fieldValue(authFields, "openid.op_endpoint");
   if (opEndpoint != endpointURL.absoluteURL())
   {
      LOG_WARNING_MESSAGE("invalid assertion op_endpoint: " + opEndpoint);
      responseHandler(false);
      return;
   }
   
   // verify the nonce 
   std::string nonce = fieldValue(authFields, "openid.response_nonce");
   if (nonce.empty())
   {
      errorHandler(Error(errc::InvalidServiceResponse, ERROR_LOCATION));
      return;
   }
   if (!open_id::checkNonce(endpointURL.absoluteURL(), nonce))
   {
      responseHandler(false);
      return;
   }
      
   // see if our handle was invalid. if it was then remove it and
   // verify directly
   std::string invalidateHandle = fieldValue(authFields, 
                                             "openid.invalidate_handle");
   if (!invalidateHandle.empty())
   {
      // remove the handle
      associationCache().remove(endpointURL, invalidateHandle);
      
      // perform direct verification
      checkAuthentication(ioService,
                          endpointURL,
                          authFields,
                          responseHandler,
                          errorHandler);

      return;
   }
   
   // check for a cached assoc handle passed back to us. if we no longer have
   // this handle or it has expired then verify directly
   std::string assocHandle = fieldValue(authFields, "openid.assoc_handle");
   Association association ;
   if (!associationCache().lookup(endpointURL, assocHandle, &association))
   {
      // we don't have this assoc handle, perform direct verification
      checkAuthentication(ioService,
                          endpointURL,
                          authFields,
                          responseHandler,
                          errorHandler);

      return;
   }
   
   // get the signature 
   std::string signature = fieldValue(authFields, "openid.sig");
   if (signature.empty())
   {
      errorHandler(Error(errc::InvalidServiceResponse, ERROR_LOCATION));
      return;
   }
   
   // concatenate signed fields together
   std::string openidSigned = fieldValue(authFields, "openid.signed");
   if (openidSigned.empty())
   {
      errorHandler(Error(errc::InvalidServiceResponse, ERROR_LOCATION));
      return;
   }

   std::vector<std::string> signedFieldList;
   std::string signedFields ;
   using namespace boost;
   char_separator<char> fieldSeparator(",");
   tokenizer<char_separator<char> > fieldTokens(openidSigned, fieldSeparator);
   for (tokenizer<char_separator<char> >::iterator 
            fieldIter = fieldTokens.begin(); 
            fieldIter != fieldTokens.end();
            ++fieldIter)
   {
      std::string name = *fieldIter ;
      signedFields += name;
      signedFields += ":";
      signedFields += fieldValue(authFields, "openid." + name);
      signedFields += "\n";
      signedFieldList.push_back("openid." + name);
   }

   // confirm that the email address is signed
   std::string axPrefix = nsPrefix(authFields, "http://openid.net/srv/ax/1.0");
   std::string emailField = axPrefix + "value.email";
   if (std::find(signedFieldList.begin(), signedFieldList.end(), emailField) ==
                                                         signedFieldList.end() )
   {
      errorHandler(Error(errc::InvalidServiceResponse, ERROR_LOCATION));
      return;
   }
   
   // get the hmac, 
   std::vector<unsigned char> hmac;
   Error error = core::system::crypto::HMAC_SHA1(signedFields,
                                                 association.macKeyBytes(),
                                                 &hmac);
   if (error)
   {
      errorHandler(Error(errc::EncryptionError, error, ERROR_LOCATION));
      return;
   }
   
   // base64 encode it
   std::string encodedHmac;
   error = core::system::crypto::base64Encode(hmac, &encodedHmac);
   if (error)
   {
      errorHandler(Error(errc::EncryptionError, error, ERROR_LOCATION));

      return;
   }
   
   // compare the provided and computed signatures
   if (signature != encodedHmac)
   {
      LOG_WARNING_MESSAGE("invalid assertion signature: " + signature);
      responseHandler(false);
   }
   else
   {
      responseHandler(true);
   }
}

namespace {

void checkAuthenticationResponseHandler(
       const ValidationResponseHandler& originalResponseHandler,
       const ErrorHandler& originalErrorHandler,
       const http::Response& response)
{
   // parse out the fields of the response
   http::Fields responseFields ;
   open_id::extractKeyValueMessage(response.body(), &responseFields);

   // look for is_valid field
   std::string isValid = http::util::fieldValue(responseFields, "is_valid");
   if (!isValid.empty())
   {
      // set pIsValid out param and return success
      originalResponseHandler(isValid == "true");
   }
   else
   {
      originalErrorHandler(Error(errc::InvalidServiceResponse,
                                 ERROR_LOCATION));
   }
}

} // anonymous namespace
   
void checkAuthentication(
         boost::asio::io_service& ioService,
         const core::http::URL& endpointURL,
         const core::http::Fields& authFields,
         const ValidationResponseHandler& responseHandler,
         const ErrorHandler& errorHandler)
{
   // make a copy of the fields (substituting the value of openid.mode with
   // check_authentication)
   http::Fields requestFields ;
   for (http::Fields::const_iterator it = authFields.begin();
        it != authFields.end();
        ++it)
   {
      // change only openid.mode as per spec (11.4.2.1. Request Parameters)
      if (it->first == "openid.mode")
      {
         requestFields.push_back(std::make_pair(it->first, 
                                                "check_authentication"));
      }
      else
      {
         requestFields.push_back(*it);
      }
   }
   
   // build the query string off of the fields
   std::string queryString ;
   http::util::buildQueryString(requestFields, &queryString);
      
   // create async ssl client
   boost::shared_ptr<http::TcpIpAsyncClientSsl> pClient(
               new http::TcpIpAsyncClientSsl(ioService,
                                             endpointURL.host(),
                                             "https",
                                             true));

   // build request
   http::Request& request = pClient->request();
   request.setMethod("GET");
   request.setUri(endpointURL.path() + "?" + queryString);
   request.setHeader("Host", endpointURL.host());
   request.setHeader("Accept", "*/*");

   // execute
   pClient->execute(boost::bind(checkAuthenticationResponseHandler,
                                responseHandler,
                                errorHandler,
                                _1),
                    boost::bind(errorHandler, _1));
}
   
Error extractAuthInfo(const http::Fields& authFields, AuthInfo* pAuthInfo)
{
   // extract and validate identity
   pAuthInfo->identity = http::util::fieldValue(authFields,"openid.claimed_id");
   if (pAuthInfo->identity.empty())
      return Error(errc::InvalidServiceResponse, ERROR_LOCATION);
   
   // extract and validate email
   std::string axNS = "http://openid.net/srv/ax/1.0";
   pAuthInfo->email = nsValue(authFields, axNS, "value.email");
   if (pAuthInfo->email.empty())
      return Error(errc::InvalidServiceResponse, ERROR_LOCATION);

   return Success();
}
   
std::string nsPrefix(const core::http::Fields& fields, const std::string& ns)
{
   // determine the namespace prefix
   for (http::Fields::const_iterator it = fields.begin();
        it != fields.end();
        ++it)
   {
      if (it->second == ns)
      {
         std::string key = it->first;
         std::string prefix("openid.ns.");
         if (key.find(prefix) == 0 &&
             key.length() > prefix.length())
         {
            return "openid." + key.substr(prefix.length()) + ".";
         }
      }
   }
   
   // didn't find it
   return std::string();
}

std::string nsValue(const core::http::Fields& fields,
                    const std::string& ns, 
                    const std::string& key)
{
   std::string prefix = nsPrefix(fields, ns);
   if (!prefix.empty())
      return http::util::fieldValue(fields, prefix + key);
   else
      return std::string();
}

Error initialize()
{
   initializeNonceDatabase();
   return Success();
}

} // namespace open_id
} // namespace google_auth
} // namespace server
} // namespace rstudio


