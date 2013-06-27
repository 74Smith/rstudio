/*
 * ServerAuth.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */


// NOTE: here are some additional work items to make us more robust and bring
// us into 100%conformance with the open-id spec:

// UTF-8 encoding/decoding (openid spec: 4.1. Protocol Messages and
// 4.1.1. Key-Value Form Encoding). This applies to:
//   - extraction of fields in opResponse
//   - buildQueryString in checkId 
//   - extraction of KeyValue format in extractKeyValueMessage
//   - note in checkAuthentication we need to mirror the request back so
//     it is possible in this case shouldn't decode/encode

// address efficiency of sending 3 cookies back and forth -- is there
// a way to have just one or two cookies (or perhaps consolidate the 
// kOpIdentifier and kActiveUserIdentity into a single one)

// consider rotation of server keys used to sign cookies (dynamically
// generate then support both keys for the cookie interval)

// persist nonces (perhaps using boost::serialization support of
// boost::multi_index_collection or perhaps by moving to berkely-db or sqlite)

// make sure our server clock is periodically synced to the time server
// (prevent clock skew for nonces) once we do this could we tighen up the
// nonce window (currently 30 min)

// look into Request Forging (XSRF)

// validate SSL connections to google

// add timeout support to ssl client and apply reasonable timeouts
// the various direct calls we make (endpoint discovery, association,
// and direct verification via check_authentication).

// note that we currently only allow outbound ssl connections to
// google. if we expand the supported providers we need to implement 
// simillar restrictions for other supported providers. if we want to 
// suppport arbitrary providers it still seems like we have to indicate
// in advance which ones we want to trust.

// can do more sophisticated validation of google apps op providers
// may not be necessary unless we open up to providers beyond google
// see: http://code.google.com/apis/apps/sso/openid_reference_implementation.html
// see: http://groups.google.com/group/google-federated-login-api/web/openid-discovery-for-hosted-domains?pli=1

// make extraction of the URI is discoverEndpointURL a bit more
// robust visa vi XML namespaces (see 7.3.2.1.1. OP Identifier Element)

// 9.2.1. Using the Realm for Return URL Verification indicates that the
// OP should perform discovery on the RP to verify the return_to URL. Google
// doesn't mention this in their docs and we don't use the Yadis protocol to
// publish valid return_to URLs. should we do this?

// 11.2. Verifying Discovered Information indicates that we need to
// perform discovery on the claimed identifier included in the positive
// assertion to make sure that the op is authorized to make assertions
// about the claimed identifier


#include "ServerGoogleAuth.hpp"

#include <string>

#include <boost/function.hpp>
#include <boost/algorithm/string/trim.hpp>

#include <core/Log.hpp>
#include <core/Settings.hpp>
#include <core/StringUtils.hpp>

#include <core/text/TemplateFilter.hpp>

#include <core/http/URL.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/Util.hpp>

#include <core/json/JsonRpc.hpp>

#include <monitor/MonitorClient.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureCookie.hpp>
#include <server/auth/ServerValidateUser.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>

#include "open_id/OpenId.hpp"

using namespace core ;

namespace server {
namespace google_auth {

// Cookie manipulation
namespace {

// cookie names
const char * const kOpIdentifier = "RSOpId";
const char * const kClaimedIdentifier = "RsClamiedId";
const char * const kUserIdentifier = "RSUserIden";
const char * const kActiveUserIdentifier = "RSActiveUserId";
const char * const kLoginFlag = "RSLoginFlag";
const char * const kCookiePath = ""; // implicit cookie path--uses path of request

void setDurableIdentifierCookie(const std::string& name,
                                const std::string& value,
                                const http::Request& request,
                                http::Response* pResponse)
{
   // the lifespan of the cookie determines how many days of inactivity
   // will cause us to re-prompt the user for their identity
   const int kExpirationDays = 30;

   // set the cookie
   auth::secure_cookie::set(name,
                            value,
                            request,
                            boost::posix_time::hours(24*kExpirationDays),
                            boost::gregorian::days(kExpirationDays),
                            kCookiePath,
                            pResponse);
}

http::URL getClaimedIdentifier(const http::Request& request)
{
   std::string claimedIdentifer = auth::secure_cookie::readSecureCookie(
                                                        request,
                                                        kClaimedIdentifier);
   return http::URL(claimedIdentifer);
}

void setClaimedIdentifier(const http::URL& claimedIdentifier,
                          const http::Request& request,
                          http::Response* pResponse)
{
   setDurableIdentifierCookie(kClaimedIdentifier,
                              claimedIdentifier.absoluteURL(),
                              request,
                              pResponse);
}

void removeClaimedIdentifier(const http::Request& request,
                             http::Response* pResponse)
{
   auth::secure_cookie::remove(request,
                               kClaimedIdentifier,
                               kCookiePath,
                               pResponse);
}


http::URL getOpIdentifier(const http::Request& request)
{
   std::string opIdentifer = auth::secure_cookie::readSecureCookie(
                                                             request,
                                                             kOpIdentifier);
   return http::URL(opIdentifer);
}

void setOpIdentifier(const http::URL& opIdentifierURL,
                    const http::Request& request,
                    http::Response* pResponse)
{
   setDurableIdentifierCookie(kOpIdentifier,
                              opIdentifierURL.absoluteURL(),
                              request,
                              pResponse);
}

void removeOpIdentifier(const http::Request& request,
                        http::Response* pResponse)
{
   auth::secure_cookie::remove(request, kOpIdentifier, kCookiePath, pResponse);
}

std::string getActiveUserIdentifier(const http::Request& request)
{
   return auth::secure_cookie::readSecureCookie(request, kActiveUserIdentifier);
}

void setUserIdentifier(const std::string& userIdentifier,
                       const http::Request& request,
                       http::Response* pResponse)
{
   // determines the amount of time after which this cookie will become
   // invalid. note that the client proactively attempts to renew the
   // users auth status every 5 minutes, and also makes a last ditch attempt to
   // renew their auth status if an UNAUTHORIZED error occurs
   const int kUserIdExpirationMinutes =  30;

   // set the cookie
   auth::secure_cookie::set(kUserIdentifier,
                            userIdentifier,
                            request,
                            boost::posix_time::minutes(
                                                   kUserIdExpirationMinutes),
                            kCookiePath,
                            pResponse);

   // set the active user identifier which will live on after the user
   // identifier expires. for a checkid_immediate to succeed it must
   // match this user identifier
   const int kActiveUserIdExpirationDays = 365; // "forever"
   auth::secure_cookie::set(kActiveUserIdentifier,
                            userIdentifier,
                            request,
                            boost::posix_time::hours(24 * kActiveUserIdExpirationDays),
                            boost::gregorian::days(kActiveUserIdExpirationDays),
                            kCookiePath,
                            pResponse);
}

void removeUserIdentifier(const http::Request& request,
                          http::Response* pResponse)
{
   auth::secure_cookie::remove(request, kUserIdentifier, kCookiePath, pResponse);
   auth::secure_cookie::remove(request, kActiveUserIdentifier, kCookiePath, pResponse);
}

void setLoginFlag(const http::Request& request, http::Response* pResponse)
{
   const int kExpirationDays = 365; // "forever"
   auth::secure_cookie::set(kLoginFlag,
                            "1",
                            request,
                            boost::posix_time::hours(24 * kExpirationDays),
                            boost::gregorian::days(kExpirationDays),
                            kCookiePath,
                            pResponse);
}

void clearLoginFlag(const http::Request& request, http::Response* pResponse)
{
   auth::secure_cookie::remove(request, kLoginFlag, kCookiePath, pResponse);
}

bool isLoginFlagSet(const http::Request& request)
{
   return auth::secure_cookie::readSecureCookie(request, kLoginFlag) == "1";
}

} // anonymous namespace

namespace { 

const char * const kOpSignIn = "/auth-op-sign-in";
const char * const kOpUserResponse = "/auth-op-user-response";
const char * const kOpJsonResponse = "/auth-op-json-response";

const char * const kUsername = "username";

const char * const kErrorParam = "error";
const char * const kErrorDisplay = "errorDisplay";
const char * const kErrorMessage = "errorMessage";

const char * const kAppUri = "appUri";

http::URL opIdentifierURLFromUsername(const std::string& username)
{
   // find @ (confirm it has text after it)
   size_t atLoc = username.find('@');
   if (atLoc == std::string::npos)
      return http::URL();
   if ( (atLoc+1) >= username.length())
      return http::URL();
   
   // get domain
   std::string domain = username.substr(atLoc+1);
   
   // return the appropriate op dentifer url
   if (domain == "gmail.com")
   {
      return http::URL("https://www.google.com/accounts/o8/id");
   }
   else
   {
      return http::URL("https://www.google.com/accounts/o8/site-xrds?hd=" +
                       domain);
   }
}

std::string applicationSignInPath(const std::string& appUri,
                                  const std::string& errorMessage)
{
   // build fields
   http::Fields fields ;
   fields.push_back(std::make_pair(kAppUri, appUri));
   if (!errorMessage.empty())
     fields.push_back(std::make_pair(kErrorParam, errorMessage));

   // build query string
   std::string queryString ;
   if (!fields.empty())
     http::util::buildQueryString(fields, &queryString);

   // generate url
   std::string signInPath = auth::handler::kSignIn;
   if (!queryString.empty())
     signInPath += ("?" + queryString);
   return signInPath;
}

// callbacks which provide extensibility on responses to op-checkid
// requests (some, like checkid_setup, need to show UI to the end user, others,
// like checkid_immediate, should never show UI since they will be in 
// a hiddenn iframe on the client
  
typedef boost::function<void(const http::Request&,
                             const std::string&,
                             const Error&,
                             const ErrorLocation&,
                             http::Response*)> ErrorResponseFunction;

typedef boost::function<void(const http::Request&,
                             const std::string&,
                             const std::string&,
                             const ErrorLocation&,
                             bool logError,
                             http::Response*)> ErrorMsgResponseFunction;
   
struct ClientResponseFunctions
{
   boost::function<void(const http::Request&, const std::string&, http::Response*)> cancel;
   ErrorResponseFunction error;
   ErrorMsgResponseFunction errorMsg;
   boost::function<void(const http::Request&, const std::string&, bool, http::Response*)> setupNeeded;
   boost::function<void(const http::Request&, const std::string&, http::Response*)> authenticated;
};
   
// implementations of response functions which show ui

void redirectToSignInURL(const http::Request& request,
                         const std::string& appUri,
                         http::Response* pResponse)
{
   pResponse->setMovedTemporarily(
                        request,
                        applicationSignInPath(appUri, std::string()));
}
   
void redirectToSetupURL(const http::Request& request,
                        const std::string& appUri,
                        bool hasSession,
                        http::Response* pResponse)
{
   redirectToSignInURL(request, appUri, pResponse);
}
   
void redirectToApplication(const http::Request& request,
                           const std::string& appUri,
                           http::Response* pResponse)
{
   pResponse->setMovedTemporarily(request, appUri);
}
   
void redirectToLoginPage(const http::Request& request,
                         const std::string& appUri,
                         const std::string& errorMessage,
                         http::Response* pResponse)
{
   pResponse->setMovedTemporarily(
                         request,
                         applicationSignInPath(appUri, errorMessage));
}

void sendAuthErrorResponse(const http::Request& request,
                           const std::string& appUri,
                           const core::Error& error,
                           const core::ErrorLocation& location,
                           http::Response* pResponse)
{
   // log the error
   core::log::logError(error, location);
   
   // redirect to login page
   redirectToLoginPage(request, appUri, error.code().message(), pResponse);
}
   
void sendAuthErrorMsgResponse(const http::Request& request,
                              const std::string& appUri,
                              const std::string& errorMessage,
                              const core::ErrorLocation& location,
                              bool logError,
                              http::Response* pResponse) 
{
   // log the error if requested
   if (logError)
      core::log::logErrorMessage(errorMessage, location);
   
   // redirect to login page
   redirectToLoginPage(request, appUri, errorMessage, pResponse);
}
   
// implementations of json response functions for checkid_immediate
    
void sendJsonResponse(const http::Request& request,
                      bool value,
                      http::Response* pResponse)
{
   // even though we are sending back json we must use text/html for the 
   // content type since the GWT FormPanel requires this
   pResponse->setContentType("text/html");
   
   // create special Bool json object (required by our client RPC mechanism)
   json::Object boolObject ;
   boolObject["value"] = value;

   // set the response
   json::setJsonRpcResult(boolObject, pResponse);
}

void cancelJsonResponse(const http::Request& request,
                        const std::string& appUri,
                        http::Response* pResponse)
{
   // we don't ever expect to get cancel back from checkid_immediate
   // so log a warning
   LOG_WARNING_MESSAGE("unexpected mode (cancel) for checkid_immediate");
   
   // cancel implies that some setup was required so for the time being
   // treat this is tantamount to NOT authenticated
   sendJsonResponse(request, false, pResponse);
}
   
void authErrorJsonResponse(const http::Request& request,
                           const std::string& appUri,
                           const core::Error& error,
                           const core::ErrorLocation& location,
                           http::Response* pResponse)
{                           
   // even though we are sending back json we must use text/html for the 
   // content type since the GWT FormPanel requires this
   pResponse->setContentType("text/html");
   
   // set the response
   json::setJsonRpcError(error, pResponse);
}

void authErrorMsgJsonResponse(const http::Request& request,
                              const std::string& appUri,
                              const std::string& errorMessage,
                              const core::ErrorLocation& location,
                              bool, // never log errors in json context
                              http::Response* pResponse)
{
   authErrorJsonResponse(request,
                         appUri,
                         systemError(boost::system::errc::protocol_error,
                                     errorMessage,
                                     location),
                         location, 
                         pResponse);
}
   

void setupNeededJsonResponse(const http::Request& request,
                             const std::string& appUri,
                             bool hasSession,
                             http::Response* pResponse)
{
   sendJsonResponse(request, false, pResponse);
}   
   
void authenticatedJsonResponse(const http::Request& request,
                               const std::string& appUri,
                               http::Response* pResponse)
{
   sendJsonResponse(request, true, pResponse);
}


// openid settings
class OpenIdSettings : boost::noncopyable
{
public:
   OpenIdSettings() : setupForceLogin_(true)
   {
   }

   Error initialize()
   {
      // common addins file
      FilePath addinSettingsPath("/etc/rstudio/addins.conf");
      if (addinSettingsPath.exists())
      {
         Settings settings;
         Error error = settings.initialize(addinSettingsPath);
         if (error)
            return error;

         wwwApplicationURL_ = settings.get("www-application-url");
         setupForceLogin_ = settings.getBool("setup-force-login", true);
      }

      return Success();
   }

public:
   std::string wwwApplicationURL() const
   {
      return std::string(wwwApplicationURL_.c_str());
   }
   bool setupForceLogin() const
   {
      return setupForceLogin_;
   }

private:
   std::string wwwApplicationURL_;
   bool setupForceLogin_;
} s_openIdSettings;


std::string buildReturnToUrl(const http::Request& request,
                             const std::string& path,
                             const std::string& continueToAppUri = std::string())
{
   // determine base url
   std::string baseURL = s_openIdSettings.wwwApplicationURL();
   if (baseURL.empty()) // for debug modes with no addins.conf
      baseURL = request.absoluteUri();

   // form return to url
   std::string returnToUrl = http::URL::complete(baseURL, path);
   if (!continueToAppUri.empty())
   {
      returnToUrl += "?" + std::string(kAppUri) + "=" +
                     http::util::urlEncode(continueToAppUri);
   }

   return returnToUrl;
}


void handleEndpointForOpError(
      boost::shared_ptr<http::AsyncConnection> pConnection,
      const std::string& appUri,
      const ErrorResponseFunction& errorResponseFunction,
      const Error& error)
{
   // set error
   errorResponseFunction(pConnection->request(),
                         appUri,
                         error,
                         ERROR_LOCATION,
                         &(pConnection->response()));

   // write response
   pConnection->writeResponse();
}

void handleCheckIdAssociationForEndpointResponse(
      boost::shared_ptr<http::AsyncConnection> pConnection,
      const http::URL& claimedId,
      open_id::CheckIdMode checkIdMode,
      const std::string& returnToUrl,
      const http::URL& endpointURL,
      const open_id::Association& association)
{
   // determine realm
   std::string realm = s_openIdSettings.wwwApplicationURL();
   if (realm.empty()) // for debug modes with no addins.conf
      realm = "http://" + pConnection->request().host();

   // determine checkid params
   open_id::CheckIdParams params;
   params.realm = realm;
   params.returnTo = returnToUrl;
   // assoc handle is optional
   if (!association.empty())
      params.assocHandle = association.assocHandle();

   // check id
   open_id::checkId(endpointURL,
                    claimedId,
                    checkIdMode,
                    params,
                    pConnection->request(),
                    &(pConnection->response()));

   // write response
   pConnection->writeResponse();
}

void handleCheckIdAssociationForEndpointError(
      boost::shared_ptr<http::AsyncConnection> pConnection,
      const http::URL& claimedId,
      open_id::CheckIdMode checkIdMode,
      const std::string& returnToUrl,
      const http::URL& endpointURL,
      const Error& error)
{
   // if this fails we just log and continue since we can still validate
   // assertions using direct verfication)

   LOG_ERROR(error);

   handleCheckIdAssociationForEndpointResponse(pConnection,
                                               claimedId,
                                               checkIdMode,
                                               returnToUrl,
                                               endpointURL,
                                               open_id::Association());
}


void handleCheckIdEndpointForOpResponse(
      boost::shared_ptr<http::AsyncConnection> pConnection,
      const http::URL& claimedId,
      open_id::CheckIdMode checkIdMode,
      const std::string& returnToUrl,
      const http::URL& endpointURL)
{
   // query for an association and continue
   open_id::associationForEndpoint(
         pConnection->ioService(),
         endpointURL,
         boost::bind(handleCheckIdAssociationForEndpointResponse,
                     pConnection,
                     claimedId,
                     checkIdMode,
                     returnToUrl,
                     endpointURL,
                     _1),
         boost::bind(handleCheckIdAssociationForEndpointError,
                     pConnection,
                     claimedId,
                     checkIdMode,
                     returnToUrl,
                     endpointURL,
                     _1));
}

void sendCheckIdResponse(boost::shared_ptr<http::AsyncConnection> pConnection,
                         const http::URL& opIdentifierURL,
                         const http::URL& claimedId,
                         open_id::CheckIdMode checkIdMode,
                         const std::string& appUri,
                         const std::string& returnToUrl,
                         const ErrorResponseFunction& errorResponseFunction)
{   
   // query for the endpoint 
   open_id::endpointForOP(
         pConnection->ioService(),
         opIdentifierURL,
         boost::bind(handleCheckIdEndpointForOpResponse,
                     pConnection,
                     claimedId,
                     checkIdMode,
                     returnToUrl,
                     _1),
         boost::bind(handleEndpointForOpError,
                     pConnection,
                     appUri,
                     errorResponseFunction,
                     _1)
   );
}
   
void handleOpAuthentication(const std::string& appUri,
                            const open_id::AuthInfo& authInfo,
                            const http::Request& request,
                            const ClientResponseFunctions& clientResponse,
                            http::Response* pResponse)
{
   // get user identity
   std::string userIdentity = authInfo.email;
   
   // if this browser has an active user identifier then this is a 
   // re-authentication. therefore, the asserted identity must be
   // the same as the active user identification.
   std::string activeIdentity = getActiveUserIdentifier(request);
   if ( !activeIdentity.empty() && (activeIdentity != userIdentity) )
   {
      // new user -- must re-login
      clientResponse.setupNeeded(request, appUri, false, pResponse);
      return;
   }
   
   // convert to local username and verify the user is valid
   std::string localUsername = auth::handler::userIdentifierToLocalUsername(
                                                                userIdentity);
   if (!server::auth::validateUser(localUsername))
   {
      clientResponse.errorMsg(request,
                              appUri,
                              "Unauthorized user: " + userIdentity,
                              ERROR_LOCATION, 
                              false, // don't log error
                              pResponse);
      return;
   }
     
   // set user identifier cookie 
   setUserIdentifier(userIdentity,
                     request,
                     pResponse);

   // set claimed id
   setClaimedIdentifier(http::URL(authInfo.identity), request, pResponse);
   
   // if this is a login then notify the monitor
   if (isLoginFlagSet(request))
   {
      using namespace monitor::events;
      monitor::monitorClient().logEvent(Event(
                                           kAuthScope,
                                           kAuthLoginEvent,
                                           localUsername,
                                           core::system::currentProcessId()));
   }

   // always clear the login flag
   clearLoginFlag(request, pResponse);

   // authenticated!
   clientResponse.authenticated(request, appUri, pResponse);
   
}

void handleAssertionValidationResponse(
      boost::shared_ptr<http::AsyncConnection> pConnection,
      const std::string& appUri,
      const http::Fields& fields,
      const ClientResponseFunctions& clientResponse,
      bool isValid)
{
   // alias request and response
   const http::Request& request = pConnection->request();
   http::Response* pResponse = &(pConnection->response());

   if (isValid)
   {
      // get auth info fields
      open_id::AuthInfo authInfo;
      Error error = open_id::extractAuthInfo(fields, &authInfo);
      if (error)  // error getting fields
      {
        clientResponse.error(request,
                             appUri,
                             error,
                             ERROR_LOCATION,
                             pResponse);
      }
      else
      {
         // got a fully legit authentication, handle it
         handleOpAuthentication(appUri,
                                authInfo,
                                request,
                                clientResponse,
                                pResponse);
      }
   }
   else
   {
     clientResponse.errorMsg(request,
                             appUri,
                             "auth response not valid",
                             ERROR_LOCATION,
                             true, // log error
                             pResponse);


   }

   pConnection->writeResponse();
}

void handleAssertionValidationError(
       boost::shared_ptr<http::AsyncConnection> pConnection,
       const std::string& appUri,
       const ErrorResponseFunction& errorResponseFunction,
       const Error& error)
{
   // alias request and response
   const http::Request& request = pConnection->request();
   http::Response* pResponse = &(pConnection->response());

   errorResponseFunction(request, appUri, error, ERROR_LOCATION, pResponse);

   pConnection->writeResponse();
}

void handleAssertionEndpointForOpResponse(
      boost::shared_ptr<http::AsyncConnection> pConnection,
      const std::string& appUri,
      const std::string& returnToUrl,
      const http::Fields& fields,
      const ClientResponseFunctions& clientResponse,
      const http::URL& endpointURL)
{
   // validate the assertion
   open_id::validatePositiveAssertion(
         pConnection->ioService(),
         endpointURL,
         returnToUrl,
         fields,
         boost::bind(handleAssertionValidationResponse,
                     pConnection,
                     appUri,
                     fields,
                     clientResponse,
                     _1),
         boost::bind(handleAssertionValidationError,
                     pConnection,
                     appUri,
                     clientResponse.error,
                     _1)
         );

}

void handleOpPositiveAssertion(
      boost::shared_ptr<http::AsyncConnection> pConnection,
      const std::string& appUri,
      const std::string& returnToUrl,
      const http::Fields& fields,
      const ClientResponseFunctions& clientResponse)
{
   // alias request and response
   const http::Request& request = pConnection->request();
   http::Response* pResponse = &(pConnection->response());

   // get the op identifier which was stored prior to the checkid call
   // to the provider
   http::URL opIdentifierURL = getOpIdentifier(request);
   if (opIdentifierURL.empty())
   {
      clientResponse.errorMsg(request,
                              appUri,
                              "Error communicating with Google. Please try again.",
                              ERROR_LOCATION,
                              true, // log error
                              pResponse);

      pConnection->writeResponse();
      return;
   } 
   

   // query for the endpoint 
   open_id::endpointForOP(
         pConnection->ioService(),
         opIdentifierURL,
            boost::bind(handleAssertionEndpointForOpResponse,
                     pConnection,
                     appUri,
                     returnToUrl,
                     fields,
                     clientResponse,
                     _1),
            boost::bind(handleEndpointForOpError,
                     pConnection,
                     appUri,
                     clientResponse.error,
                     _1)
         );
}
   


void opResponse(boost::shared_ptr<http::AsyncConnection> pConnection,
                const std::string& appUri,
                const std::string& returnToUrl,
                const ClientResponseFunctions& clientResponse)
{
   // alias request and response
   const http::Request& request = pConnection->request();
   http::Response* pResponse = &(pConnection->response());

   // extract a copy of the fields (accept POST or get)
   http::Fields fields ;
   if (request.method() == "POST")
      fields = request.formFields();
   else
      fields = request.queryParams();
   
   // get the mode 
   std::string mode = http::util::fieldValue(fields, "openid.mode");
   if (mode.empty()) // no mode specified
   {
      clientResponse.errorMsg(request,
                              appUri,
                              "no openid.mode specified",
                              ERROR_LOCATION, 
                              true, // log error
                              pResponse);

      pConnection->writeResponse();
   }
   
   // mode: cancel (redirect to login page)
   else if (mode == "cancel")
   {
      clientResponse.cancel(request, appUri, pResponse);
      pConnection->writeResponse();
   }
   
   // mode: error (as per 5.2.3. Indirect Error Responses)
   else if (mode == "error")
   {
      // NOTE: in practice we have observed that Google does not ever send
      // the "error" mode back -- rather, they redirect to a simple "The page
      // you requested is invalid" message. Even so, this is here for when
      // Google starts sending the error message back...
      
      std::string error = http::util::fieldValue(fields, "openid.error");
      if (error.empty())
         error = "Unknown error during authentication";
      clientResponse.errorMsg(request,
                              appUri,
                              error,
                              ERROR_LOCATION,
                              true, // log error
                              pResponse);

      pConnection->writeResponse();
   }
   
   // mode: setup_needed (only applies to checkid_immediate)
   else if (mode == "setup_needed")
   {
      // determine if we have a session
      std::string uiNS = "http://specs.openid.net/extensions/ui/1.0";
      std::string uiMode = open_id::nsValue(fields, uiNS, "mode");
      bool hasSession = (uiMode == "x-has-session");
   
      // call setup needed
      clientResponse.setupNeeded(request, appUri, hasSession, pResponse);

      pConnection->writeResponse();
   }

   // mode: id_res (positive assertion)
   else if (mode == "id_res")
   {
      // handle positive assertion
      handleOpPositiveAssertion(pConnection,
                                appUri,
                                returnToUrl,
                                fields, 
                                clientResponse);
   }
   
   // mode not recognized 
   else
   {
      clientResponse.errorMsg(request,
                              appUri,
                              "unrecognized mode: " + mode,
                              ERROR_LOCATION,
                              true, // log error
                              pResponse);

      pConnection->writeResponse();
   }
}


void redirectToRefreshCredentialsAndContinue(const http::Request& request,
                                             http::Response* pResponse)
{
   // instruct the refresh credentails handler to redirect back to THIS url

   std::string path = std::string(auth::handler::kRefreshCredentialsAndContinue) +
                      "?uriAfterRefresh=" + http::util::urlEncode(request.uri());

   pResponse->setMovedTemporarily(request, path);
}

std::string getUserIdentifier(const http::Request& request)
{
   return auth::secure_cookie::readSecureCookie(request, kUserIdentifier);
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return string_utils::toLower(userIdentifier);
}


bool mainPageFilter(const core::http::Request& request,
                    core::http::Response* pResponse)
{
   // check for user identity, if we have one then allow the request to proceed
   std::string userIdentifier = getUserIdentifier(request);
   if (userIdentifier.empty())
   {
      // otherwise redirect to refresh credentials and instruct it to
      // return to this URL when completed
      redirectToRefreshCredentialsAndContinue(request, pResponse);
      return false;
   }
   else
   {
      return true;
   }
}

void signInThenContinue(const core::http::Request& request,
                        core::http::Response* pResponse)
{
   redirectToSignInURL(request,
                       request.uri(),
                       pResponse);
}

void refreshCredentialsThenContinue(
            boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const http::Request& request = pConnection->request();
   http::Response* pResponse = &(pConnection->response());

   // check for kOpIdentifierCookie and do checkid_immediate if we have one
   http::URL opIdentifierURL = getOpIdentifier(request);
   http::URL claimedId = getClaimedIdentifier(request);
   if (!opIdentifierURL.empty() && !claimedId.empty())
   {
      // return-to this same uri unless an explicit override was provided
      std::string returnToUri = request.queryParamValue("uriAfterRefresh");
      if (returnToUri.empty())
         returnToUri = request.uri();

      // checkid_immediate -- if we are still logged in with this
      // provider then refresh our credentials.
      sendCheckIdResponse(pConnection,
                          opIdentifierURL,
                          claimedId,
                          open_id::CheckIdImmediate,
                          request.uri(),
                          buildReturnToUrl(request, kOpUserResponse, returnToUri),
                          sendAuthErrorResponse);
   }
   else
   {
      // no op identifier, just go to sign-in page
      signInThenContinue(request, pResponse);
      pConnection->writeResponse();
   }
}

void signIn(const core::http::Request& request, 
            core::http::Response* pResponse)
{
   // clear cookies
   removeOpIdentifier(request, pResponse);
   removeUserIdentifier(request, pResponse);
      
   // set a flag indicating this is a sign-in
   setLoginFlag(request, pResponse);

   // get the path to the login file
   Options& options = server::options();
   FilePath wwwPath(options.wwwLocalPath());
   FilePath signInFilePath = wwwPath.complete("templates/google-sign-in.htm");
   
   // setup template variables 
   std::string error = request.queryParamValue(kErrorParam);
   std::map<std::string,std::string> variables ;
   if (!error.empty())
   {
      variables[kErrorDisplay] = "block";
      variables[kErrorMessage] = error ;
   }
   else
   {
      variables[kErrorDisplay] = "none";
   }

   // get the application uri the user was on the way to (default to
   // root location if it isn't specified)
   variables[kAppUri] = request.queryParamValue(kAppUri);
   
   // return login (processing template)
   pResponse->setNoCacheHeaders();
   text::TemplateFilter templateFilter(variables);
   pResponse->setFile(signInFilePath, request, templateFilter);
   pResponse->setContentType("text/html");
}
   

void opSignIn(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const http::Request& request = pConnection->request();
   http::Response* pResponse = &(pConnection->response());

   // delete any existing user identifier
   removeUserIdentifier(request, pResponse);

   // read the app uri (default to root location if none specified)
   std::string appUri = request.formFieldValue(kAppUri);
   if (appUri.empty())
      appUri = "/";
   
   // read the username
   std::string username = request.formFieldValue(kUsername);
   boost::algorithm::trim(username);
   username = string_utils::toLower(username);
   if (username.empty())
   {
      redirectToLoginPage(request, appUri, "Username not specified", pResponse);
      pConnection->writeResponse();
      return;
   }
   
   // validate the user exists on the system 
   if (!server::auth::validateUser(username))
   {
      // redirect
      redirectToLoginPage(request,
                          appUri,
                          "Unauthorized user: " + username,
                          pResponse);
      pConnection->writeResponse();
      return;
   }
   
   // determine the op identifier URL
   http::URL opIdentifierURL = opIdentifierURLFromUsername(username) ;
   if (opIdentifierURL.empty())
   {
      redirectToLoginPage(request,
                          appUri,
                          "Invalid username: " + username,
                          pResponse);
      pConnection->writeResponse();
      return;
   }

   // save the op identifier into a cookie (used both for direct
   // validation when necessary and also as a reminder of the user's
   // op for auto-refreshing credentials)
   setOpIdentifier(opIdentifierURL, request, pResponse);

   // check id (force login if requested)
   open_id::CheckIdMode mode = s_openIdSettings.setupForceLogin() ?
                                          open_id::CheckIdSetupForceLogin :
                                          open_id::CheckIdSetup;
   sendCheckIdResponse(pConnection,
                       opIdentifierURL,
                       http::URL(),
                       mode,
                       appUri,
                       buildReturnToUrl(request, kOpUserResponse, appUri),
                       sendAuthErrorResponse);
}
   
void opUserResponse(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // initialize response functions to redirect the user-agent as 
   // appropriate (since this is a checkid_setup it is required that we
   // interact directly with the user)
   ClientResponseFunctions clientResponse;
   clientResponse.cancel = redirectToSignInURL;
   clientResponse.error = sendAuthErrorResponse;
   clientResponse.errorMsg = sendAuthErrorMsgResponse;
   clientResponse.setupNeeded = redirectToSetupURL;
   clientResponse.authenticated = redirectToApplication;
   
   // call generic response handler with our response functions
   const http::Request& request = pConnection->request();
   std::string appUri = request.queryParamValue(kAppUri);
   opResponse(pConnection,
              appUri,
              buildReturnToUrl(request, kOpUserResponse, appUri),
              clientResponse);
}
   
void opUpdateCredentials(
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const http::Request& request = pConnection->request();
   http::Response* pResponse = &(pConnection->response());

   // get the op identifer url and do checkid_immediate if we have one
   http::URL opIdentifierURL = getOpIdentifier(request);
   http::URL claimedId = getClaimedIdentifier(request);
   if (!opIdentifierURL.empty() && !claimedId.empty())
   {
      // return to op json response
      std::string returnToURL =  buildReturnToUrl(request, kOpJsonResponse);
      sendCheckIdResponse(pConnection,
                          opIdentifierURL,
                          claimedId,
                          open_id::CheckIdImmediate, 
                          "",
                          returnToURL,
                          authErrorJsonResponse);
   }
   else
   {
      setupNeededJsonResponse(request, "", false, pResponse);
      pConnection->writeResponse();
   }
}
   
void opJsonResponse(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // intialize response functions to send back json indicating status 
   // of the checkid_immediate (we send back json because the response is
   // is being handled/parsed within a hidden iframe on the client)
   ClientResponseFunctions clientResponse;
   clientResponse.cancel = cancelJsonResponse;
   clientResponse.error = authErrorJsonResponse;
   clientResponse.errorMsg = authErrorMsgJsonResponse;
   clientResponse.setupNeeded = setupNeededJsonResponse;
   clientResponse.authenticated = authenticatedJsonResponse;
   
   // build return to url
   const http::Request& request = pConnection->request();
   std::string returnToURL = buildReturnToUrl(request, kOpJsonResponse);

   // call generic response handler with our response functions
   opResponse(pConnection,
              "", // no app-uri
              returnToURL,
              clientResponse);
}
 

void signOut(const core::http::Request& request,
             core::http::Response* pResponse)
{
   // register logout with monitor if we have the username
   std::string userIdentifier = getUserIdentifier(request);
   if (!userIdentifier.empty())
   {
      std::string username = userIdentifierToLocalUsername(userIdentifier);

      using namespace monitor::events;
      monitor::monitorClient().logEvent(Event(
                                           kAuthScope,
                                           kAuthLogoutEvent,
                                           username,
                                           core::system::currentProcessId()));
   }

   // clear cookies
   removeOpIdentifier(request, pResponse);
   removeClaimedIdentifier(request, pResponse);
   removeUserIdentifier(request, pResponse);
   
   // redirect to login page
   redirectToLoginPage(request,
                       "", // default app uri
                       "", // no error message
                       pResponse);
}

void handleLegacyAuthRequest(const core::http::Request& request,
                             core::http::Response* pResponse)
{
   pResponse->setError(http::status::NotFound,
                       request.uri() + " not found");
}

} // anonymous namespace


Error initialize()
{

   if (server::options().getOverlayOption(kAuthGoogleAccounts) == "1")
   {
      // register ourselves as the auth handler
      server::auth::handler::Handler gaHandler;
      gaHandler.getUserIdentifier = getUserIdentifier;
      gaHandler.userIdentifierToLocalUsername = userIdentifierToLocalUsername;
      gaHandler.mainPageFilter = mainPageFilter;
      gaHandler.signInThenContinue = signInThenContinue;
      gaHandler.refreshCredentialsThenContinue = refreshCredentialsThenContinue;
      gaHandler.updateCredentials = opUpdateCredentials;
      gaHandler.signIn = signIn;
      gaHandler.signOut = signOut;
      auth::handler::registerHandler(gaHandler);

      // add open-id specific handlers
      uri_handlers::add(kOpSignIn, opSignIn);
      uri_handlers::add(kOpUserResponse, opUserResponse);
      uri_handlers::add(kOpJsonResponse, opJsonResponse);

      // register to handle legacy auth/ urls (so the logs don't get cluttered)
      uri_handlers::addBlocking("/auth/", handleLegacyAuthRequest);

      // initialize open-id settings
      Error error = s_openIdSettings.initialize();
      if (error)
         return error;

      // initialize openid
      return open_id::initialize();
   }
   else
   {
      return Success();
   }

}

} // namespace google_auth
} // namespace server
