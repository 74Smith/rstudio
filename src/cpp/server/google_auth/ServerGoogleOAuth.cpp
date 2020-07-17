/*
 * ServerGoogleOAuth.cpp
 *
 * Copyright (C) 2009-19 by RStudio, PBC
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

#include "ServerGoogleOAuth.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/format.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <core/Settings.hpp>
#include <core/FileSerializer.hpp>

#include <core/text/TemplateFilter.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/URL.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/CSRFToken.hpp>

#include <core/json/JsonRpc.hpp>

#include <monitor/MonitorClient.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerValidateUser.hpp>

#include <session/SessionConstants.hpp>

#include "AccountsMapping.hpp"
#include "../ServerLoginPages.hpp"

#define kAuthGoogleSignIn "auth-google-sign-in"
#define kAuthGoogleCallback "auth-google-callback"

using namespace rstudio::core ;

namespace rstudio {
namespace server {
namespace google_auth {
namespace oauth {

namespace {

const char * const kAppUri = "appUri";

std::string buildReturnToUrl(const http::Request& request,
                             const std::string& path)
{
   // determine base url
   //
   // our first preference is to check if the server option
   // is set to specifically overwrite the redirect base url
   //
   // next we check the X-Forwarded-Host header
   // which specifies if the request was proxied and what the proxy's
   // name is, allowing us to redirect back to the proxy
   //
   // otherwise, we just redirect back to our own base uri
   std::string baseURL = request.absoluteUri();

   std::string overrideBaseUri = options().getOverlayOption(kAuthGoogleAccountsRedirectBaseUri);
   if (!overrideBaseUri.empty())
      baseURL = overrideBaseUri;
   else
   {
      std::string forwardedHost = request.headerValue("X-Forwarded-Host");
      if (!forwardedHost.empty())
      {
         // get the protocol that was specified in the request
         std::string protocol = request.headerValue("X-Forwarded-Proto");
         if (protocol.empty())
            protocol = "http";

         baseURL = protocol + "://" + forwardedHost;
      }
   }

   // form return to url
   std::string returnToUrl = http::URL::complete(baseURL, path);
   return returnToUrl;
}


std::string applicationSignInPath(const std::string& appUri,
                                  ErrorType error = kErrorNone)
{
   // build fields
   http::Fields fields ;
   fields.push_back(std::make_pair(kAppUri, appUri));
   if (error != kErrorNone)
     fields.push_back(std::make_pair(kErrorParam, safe_convert::numberToString(error)));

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

FilePath clientSecretPath()
{
   return FilePath("/etc/rstudio/google-client-secret");
}

struct ClientSecret
{
   std::string id;
   std::string secret;

   bool empty() const { return id.empty() || secret.empty(); }
};

ClientSecret& clientSecret()
{
   static ClientSecret instance;

   if (instance.empty())
   {
      FilePath secretFilePath = clientSecretPath();
      core::Settings settings;
      Error error = settings.initialize(secretFilePath);
      if (error)
         LOG_ERROR(error);

      instance.id = settings.get("client-id");
      instance.secret = settings.get("client-secret");

      if (instance.id.empty())
      {
         LOG_ERROR_MESSAGE("Required field 'client-id' not found in " +
                           secretFilePath.getAbsolutePath());
      }

      if (instance.secret.empty())
      {
         LOG_ERROR_MESSAGE("Required field 'client-secret' not found in " +
                           secretFilePath.getAbsolutePath());
      }
   }

   return instance;
}

void redirectToLoginPage(const http::Request& request,
                         const std::string& appUri,
                         ErrorType error,
                         http::Response* pResponse)
{
   pResponse->setMovedTemporarily(
                         request,
                         applicationSignInPath(appUri, error));
}

std::string getUserIdentifier(const http::Request& request)
{
   return core::http::secure_cookie::readSecureCookie(request, kUserIdCookie);
}

void removeUserIdentifier(const http::Request& request,
                          http::Response* pResponse)
{
   core::http::secure_cookie::remove(request,
                                     kUserIdCookie,
                                     server::options().wwwUrlPathPrefix(),
                                     pResponse,
                                     boost::algorithm::starts_with(request.absoluteUri(), "https"));

   if (options().authTimeoutMinutes() > 0)
   {
      core::http::secure_cookie::remove(request,
                                        kPersistAuthCookie,
                                        server::options().wwwUrlPathPrefix(),
                                        pResponse,
                                        boost::algorithm::starts_with(request.absoluteUri(), "https"));
   }
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return accountsMapping().localUsername(userIdentifier);
}

bool mainPageFilter(const http::Request& request,
                    http::Response* pResponse)
{
   // check for user identity, if we have one then allow the request to proceed
   std::string userIdentifier = auth::handler::getUserIdentifier(request, true);
   if (userIdentifier.empty())
   {
      // otherwise redirect to sign-in
      removeUserIdentifier(request, pResponse);
      pResponse->setMovedTemporarily(request,
                                     applicationSignInPath(request.uri()));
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
   // clear cookies - they are invalid if we got here
   removeUserIdentifier(request, pResponse);

   pResponse->setMovedTemporarily(request,
                                  applicationSignInPath(request.uri()));
}

void refreshCredentialsThenContinue(
            boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // no silent refresh possible so delegate to sign-in and continue
   signInThenContinue(pConnection->request(),
                      &(pConnection->response()));

   // write response
   pConnection->writeResponse();
}

void signOut(const core::http::Request& request,
             core::http::Response* pResponse)
{
   // validate sign-out request
   if (!core::http::validateCSRFForm(request, pResponse))
      return;

   // register logout with monitor if we have the username
   std::string userIdentifier = getUserIdentifier(request);
   if (!userIdentifier.empty())
   {
      std::string username = userIdentifierToLocalUsername(userIdentifier);

      using namespace monitor;
      monitor::client().logEvent(Event(kAuthScope,
                                       kAuthLogoutEvent,
                                       "",
                                       username));
   }

   // clear cookies
   removeUserIdentifier(request, pResponse);

   // invalidate the auth cookie so that it can no longer be used
   auth::handler::invalidateAuthCookie(request.cookieValue(kUserIdCookie));

   // redirect to login page
   redirectToLoginPage(request,
                       "", // default app uri
                       kErrorNone,
                       pResponse);
}

struct AuthState
{
   AuthState() : staySignedIn(false) {}
   std::string appUri;
   bool staySignedIn;
};

AuthState parseState(const std::string& state)
{
   std::size_t pos = state.find(':');
   if (pos == std::string::npos)
      return AuthState();

   AuthState authState;
   authState.appUri = state.substr(pos + 1);
   authState.staySignedIn = state.substr(0, pos) == "1";
   return authState;
}

void writeError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                const AuthState& authState,
                ErrorType error)
{
   http::Response response;
   redirectToLoginPage(pConn->request(), authState.appUri, error, &response);
   pConn->writeResponse(response);
}

void writeInvalidResponse(boost::shared_ptr<core::http::AsyncConnection> pConn,
                          const AuthState& authState,
                          const http::Response& response,
                          const ErrorLocation& errorLocation)
{
   core::log::logErrorMessage(
         loginErrorMessage(kErrorGoogleInvalid) + ": " + response.body(), errorLocation);
   writeError(pConn, authState, kErrorGoogleInvalid);
}

void handleGoogleError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                       const AuthState& authState,
                       Error error)
{
   LOG_ERROR(error);
   writeError(pConn, authState, kErrorGoogleCommunication);
}

typedef boost::function<void(
            boost::shared_ptr<core::http::AsyncConnection>,
            const AuthState&,
            const core::json::Object&)> GoogleJsonResponseHandler;

void handleGoogleJsonResponse(
                  boost::shared_ptr<core::http::AsyncConnection> pConn,
                  const AuthState& authState,
                  const core::http::Response& response,
                  const GoogleJsonResponseHandler& handler)
{
   if (response.statusCode() == http::status::Ok)
   {
      json::Value jsonBody;
      if (!jsonBody.parse(response.body()) &&
          json::isType<json::Object>(jsonBody))
      {
         handler(pConn, authState, jsonBody.getObject());
      }
      else
      {
         writeInvalidResponse(pConn, authState, response, ERROR_LOCATION);
      }
   }
   else
   {
      LOG_ERROR_MESSAGE(loginErrorMessage(kErrorGoogleStatus) + " "
                        "(" + safe_convert::numberToString(response.statusCode()) + ")" +
                        ": " + response.body());
      writeError(pConn, authState, kErrorGoogleStatus);
   }
}

void setUserIdentifier(const http::Request& request,
                       const std::string& userIdentifier,
                       bool staySignedIn,
                       http::Response* pResponse,
                       bool reuseCsrf = false)
{
   std::string csrfToken = reuseCsrf ? request.cookieValue(kCSRFTokenCookie) : std::string();

   int staySignedInDays = server::options().authStaySignedInDays();
   int authTimeoutMinutes = server::options().authTimeoutMinutes();

   bool secureCookie = options().authCookiesForceSecure() ||
                       options().getOverlayOption("ssl-enabled") == "1" ||
                       boost::algorithm::starts_with(request.absoluteUri(), "https");

   if (authTimeoutMinutes == 0)
   {
      // legacy auth expiration - users do not idle
      // and stay signed in for multiple days
      // not very secure, but maintained for those users that want this
      // optional persistance beyond the browser session
      boost::optional<boost::gregorian::days> expiry;
      if (staySignedIn)
         expiry = boost::gregorian::days(staySignedInDays);
      else
         expiry = boost::none;

      // set the cookie
      core::http::secure_cookie::set(kUserIdCookie,
                                     userIdentifier,
                                     request,
                                     boost::posix_time::hours(24 * staySignedInDays),
                                     expiry,
                                     server::options().wwwUrlPathPrefix(),
                                     pResponse,
                                     secureCookie);

      // set a cookie that is tied to the specific user list we have written
      // if the user list ever has conflicting changes (e.g. a user is locked),
      // the user will be forced to sign back in
      core::http::secure_cookie::set(kUserListCookie,
                                     auth::handler::overlay::getUserListCookieValue(),
                                     request,
                                     boost::posix_time::hours(24*staySignedInDays),
                                     expiry,
                                     server::options().wwwUrlPathPrefix(),
                                     pResponse,
                                     secureCookie);

      // add cross site request forgery detection cookie
      core::http::setCSRFTokenCookie(request, expiry, csrfToken, server::options().wwwUrlPathPrefix(), secureCookie, pResponse);
   }
   else
   {
      // new auth expiration - users are forced to sign in
      // after being idle for authTimeoutMinutes amount
      boost::optional<boost::posix_time::time_duration> expiry;
      if (staySignedIn)
         expiry = boost::posix_time::minutes(authTimeoutMinutes);
      else
         expiry = boost::none;

      // set the secure user id cookie
      core::http::secure_cookie::set(kUserIdCookie,
                                     userIdentifier,
                                     request,
                                     boost::posix_time::minutes(authTimeoutMinutes),
                                     expiry,
                                     server::options().wwwUrlPathPrefix(),
                                     pResponse,
                                     secureCookie);

      // set a cookie that is tied to the specific user list we have written
      // if the user list ever has conflicting changes (e.g. a user is locked),
      // the user will be forced to sign back in
      core::http::secure_cookie::set(kUserListCookie,
                                     auth::handler::overlay::getUserListCookieValue(),
                                     request,
                                     boost::posix_time::minutes(authTimeoutMinutes),
                                     expiry,
                                     server::options().wwwUrlPathPrefix(),
                                     pResponse,
                                     secureCookie);

      // set a cookie indicating whether or not we should persist the auth cookie
      // when it is automatically refreshed
      core::http::Cookie persistCookie(request,
                                       kPersistAuthCookie,
                                       staySignedIn ? "1" : "0",
                                       server::options().wwwUrlPathPrefix(),
                                       true,
                                       secureCookie);
      persistCookie.setExpires(boost::posix_time::minutes(authTimeoutMinutes));
      pResponse->addCookie(persistCookie);

      core::http::setCSRFTokenCookie(request, expiry, csrfToken, server::options().wwwUrlPathPrefix(), secureCookie, pResponse);
   }
}

void handleGoogleUserEmailResponse(
                  boost::shared_ptr<core::http::AsyncConnection> pConn,
                  const AuthState& authState,
                  const core::json::Object& jsonObject)
{
   std::string email;
   Error error = core::json::readObject(jsonObject, "email", &email);
   if (!error)
   {
      // convert to local username and verify the user is valid
      std::string localUsername = userIdentifierToLocalUsername(email);
      if (server::auth::validateUser(localUsername))
      {
         // ensure user is not throttled from logging in
         if (auth::handler::isUserSignInThrottled(localUsername))
         {
            writeError(pConn, authState, kErrorServer);
            return;
         }

         // ensure user is licensed to use the product
         bool isLicensed = false;
         error = auth::handler::overlay::isUserLicensed(localUsername, &isLicensed);
         if (error)
         {
            writeError(pConn, authState, kErrorUserLicenseSystemUnavailable);
            return;
         }

         if (!isLicensed)
         {
            writeError(pConn, authState, kErrorUserLicenseLimitReached);
            return;
         }

         // notify monitor of login
         using namespace monitor;
         client().logEvent(Event(kAuthScope,
                                 kAuthLoginEvent,
                                 "",
                                 localUsername));

         // set login cookie
         http::Response response;
         setUserIdentifier(pConn->request(),
                           email,
                           authState.staySignedIn,
                           &response,
                           true);

         // redirect
         response.setMovedTemporarily(pConn->request(), authState.appUri);
         response.addHeader(kRStudioNoTransformRedirect, "1");
         pConn->writeResponse(response);
      }
      else
      {
         // notify monitor of failed login
         using namespace monitor;
         client().logEvent(Event(kAuthScope,
                                 kAuthLoginFailedEvent,
                                 "",
                                 localUsername));

         writeError(pConn, authState, kErrorUserUnauthorized);
      }
   }
   else
   {
      LOG_ERROR(error);
      writeError(pConn, authState, kErrorGoogleInvalid);
   }
}

void handleGoogleAccessTokenResponse(
                  boost::shared_ptr<core::http::AsyncConnection> pConn,
                  const AuthState& authState,
                  const core::json::Object& jsonObject)
{
   std::string accessToken;
   Error error = core::json::readObject(jsonObject,
                                        "access_token", &accessToken);
   if (!error)
   {
      // request the user's email
      std::string host = "www.googleapis.com";
      boost::shared_ptr<http::TcpIpAsyncClientSsl> pClient(
        new http::TcpIpAsyncClientSsl(pConn->ioService(), host, "https", true));
      http::Request& request = pClient->request();
      request.setMethod("GET");
      request.setUri("/oauth2/v1/userinfo?alt=json");
      request.setHost(host);
      request.setHeader("Accept", "*/*");
      request.setHeader("Authorization", "Bearer " + accessToken);

      // execute request asynchronously
      using boost::bind;
      pClient->execute(bind(handleGoogleJsonResponse, pConn, authState, _1,
                            handleGoogleUserEmailResponse),
                       bind(handleGoogleError, pConn, authState, _1));
   }
   else
   {
      LOG_ERROR(error);
      writeError(pConn, authState, kErrorGoogleInvalid);
   }
}


void googleOAuthCallback(boost::shared_ptr<core::http::AsyncConnection> pConn)
{
   // alias request
   const http::Request& request = pConn->request();

   // get the state (appUri and remember me)
   AuthState authState = parseState(request.queryParamValue("state"));

   // check for code and error
   std::string code = request.queryParamValue("code");
   std::string error = request.queryParamValue("error");

   // authenticated
   if (!code.empty())
   {
      // create async ssl client
      std::string host = "accounts.google.com";
      boost::shared_ptr<http::TcpIpAsyncClientSsl> pClient(
        new http::TcpIpAsyncClientSsl(pConn->ioService(), host, "https",true));

      // prepare http request to google
      http::Request& tokenRequest = pClient->request();
      tokenRequest.setMethod("POST");
      tokenRequest.setUri("/o/oauth2/token");
      tokenRequest.setHost(host);
      tokenRequest.setContentType("application/x-www-form-urlencoded");
      tokenRequest.setHeader("Accept", "*/*");

      // add fields to body
      ClientSecret client = clientSecret();
      core::http::Fields bodyFields;
      bodyFields.push_back(std::make_pair("code", code));
      bodyFields.push_back(std::make_pair("client_id", client.id));
      bodyFields.push_back(std::make_pair("client_secret", client.secret));
      bodyFields.push_back(std::make_pair("redirect_uri",
                              buildReturnToUrl(request,kAuthGoogleCallback)));
      bodyFields.push_back(std::make_pair("grant_type", "authorization_code"));
      std::string body;
      core::http::util::buildQueryString(bodyFields, &body);
      tokenRequest.setBody(body);

      // execute request asynchronously
      using boost::bind;
      pClient->execute(bind(handleGoogleJsonResponse, pConn, authState, _1,
                            handleGoogleAccessTokenResponse),
                       bind(handleGoogleError, pConn, authState, _1));
   }
   // user cancelled
   else if (!error.empty())
   {
      writeError(pConn, authState, kErrorNone);
   }
   // unexpected reply
   else
   {
      LOG_ERROR_MESSAGE(loginErrorMessage(kErrorGoogleAuthResponse) + ": " + request.uri());
      writeError(pConn, authState, kErrorGoogleAuthResponse);
   }
}

void googleSignIn(boost::shared_ptr<core::http::AsyncConnection> pConn)
{
   const http::Request& request = pConn->request();
   http::Response& response = pConn->response();

   // encode state
   std::string appUri = request.formFieldValue("appUri");

   // strip off preceding / in the appUri path param
   // for some reason google does not like this, and will infinitely redirect back to the login page
   boost::trim_left_if(appUri, boost::is_any_of("/"));

   // fix up the redirect uri to be the original uri replaced with the redirect uri
   std::string originalUri = pConn->originalUri();
   boost::replace_all(originalUri, kAuthGoogleSignIn, appUri);
   http::URL uri(originalUri);
   appUri = uri.path();

   // again, we need to trim off preceding / characters
   boost::trim_left_if(appUri, boost::is_any_of("/"));

   std::string staySignedIn = request.formFieldValue("staySignedIn");
   if (staySignedIn != "1")
      staySignedIn = "0";
   std::string state = staySignedIn + ":" + appUri;

   // get username hint
   std::string username = request.formFieldValue("username");

   // build query string
   core::http::Fields queryParams;
   queryParams.push_back(std::make_pair("scope", "email"));
   queryParams.push_back(std::make_pair("state", state));
   queryParams.push_back(std::make_pair("redirect_uri",
                             buildReturnToUrl(request,kAuthGoogleCallback)));
   queryParams.push_back(std::make_pair("response_type", "code"));
   queryParams.push_back(std::make_pair("client_id", clientSecret().id));
   queryParams.push_back(std::make_pair("access_type", "online"));
   queryParams.push_back(std::make_pair("approval_prompt", "auto"));
   if (!username.empty())
      queryParams.push_back(std::make_pair("login_hint", username));
   std::string queryString;
   core::http::util::buildQueryString(queryParams, &queryString);

   // build url
   std::string url = "https://accounts.google.com/o/oauth2/auth?" + queryString;

   // redirect
   response.setMovedTemporarily(request, url);
   pConn->writeResponse();
}

void signIn(const core::http::Request& request,
            core::http::Response* pResponse)
{
   // any attempt to load the sign in page with a valid cookie is sent back
   std::string cookieUsername = auth::handler::getUserIdentifier(request, true);
   if (!cookieUsername.empty())
   {
      pResponse->setMovedTemporarily(request, "./");
      return;
   }

   // get the path to the login file
   Options& options = server::options();
   FilePath wwwPath(options.wwwLocalPath());
   FilePath signInFilePath = wwwPath.completePath(
                                    "templates/google-oauth-sign-in.htm");

   // setup template variables
   std::map<std::string,std::string> variables;
   fillLoginFields(request, &variables); 

   // return login (processing template)
   pResponse->setNoCacheHeaders();
   text::TemplateFilter templateFilter(variables);
   pResponse->setFile(signInFilePath, request, templateFilter);
   pResponse->setContentType("text/html");
}


} // anonymous namespace


bool isConfigured()
{
   return clientSecretPath().exists();
}

Error initialize()
{
   if (server::getServerBoolOption(kAuthGoogleAccounts) && isConfigured())
   {
      // initialize the client secret (need do do this while
      // we are root since the secret may have tight permissions)
      clientSecret();

      // register ourselves as the auth handler
      server::auth::handler::Handler gaHandler;
      gaHandler.getUserIdentifier = boost::bind(getUserIdentifier, _1);
      gaHandler.userIdentifierToLocalUsername = userIdentifierToLocalUsername;
      gaHandler.mainPageFilter = mainPageFilter;
      gaHandler.signInThenContinue = signInThenContinue;
      gaHandler.refreshCredentialsThenContinue = refreshCredentialsThenContinue;
      gaHandler.signIn = signIn;
      gaHandler.signOut = signOut;
      gaHandler.refreshAuthCookies = boost::bind(setUserIdentifier, _1, _2, _3, _4, true);
      auth::handler::registerHandler(gaHandler);

      // add google specific handlers
      uri_handlers::add("/" kAuthGoogleSignIn, googleSignIn);
      uri_handlers::add("/" kAuthGoogleCallback, googleOAuthCallback);

      return Success();
   }
   else
   {
      return Success();
   }
}

} // namespace oauth
} // namespace google_auth
} // namespace server
} // namespace rstudio
