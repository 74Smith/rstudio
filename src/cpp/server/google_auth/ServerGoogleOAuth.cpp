/*
 * ServerGoogleOAuth.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "ServerGoogleOAuth.hpp"

#include <boost/format.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/Settings.hpp>
#include <core/FileSerializer.hpp>

#include <core/text/TemplateFilter.hpp>

#include <core/http/SecureCookie.hpp>
#include <core/http/URL.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <core/json/JsonRpc.hpp>

#include <monitor/MonitorClient.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerValidateUser.hpp>
#include <server/auth/ServerCSRFToken.hpp>

#include "AccountsMapping.hpp"

#define kAuthGoogleSignIn "auth-google-sign-in"
#define kAuthGoogleCallback "auth-google-callback"

using namespace rstudio::core ;

namespace rstudio {
namespace server {
namespace google_auth {
namespace oauth {

namespace {

const char * const kErrorParam = "error";
const char * const kErrorDisplay = "errorDisplay";
const char * const kErrorMessage = "errorMessage";
const char * const kAppUri = "appUri";
const char * const kLoginPageHtml = "loginPageHtml";

const char * const kUserIdentifier = "RSUserID_Google";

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
                                  const std::string& errMessage = std::string())
{
   // build fields
   http::Fields fields ;
   fields.push_back(std::make_pair(kAppUri, appUri));
   if (!errMessage.empty())
     fields.push_back(std::make_pair(kErrorMessage, errMessage));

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
                           secretFilePath.absolutePath());
      }

      if (instance.secret.empty())
      {
         LOG_ERROR_MESSAGE("Required field 'client-secret' not found in " +
                           secretFilePath.absolutePath());
      }
   }

   return instance;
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

std::string getUserIdentifier(const http::Request& request)
{
   return core::http::secure_cookie::readSecureCookie(request, kUserIdentifier);
}

void removeUserIdentifier(const http::Request& request,
                          http::Response* pResponse)
{
   core::http::secure_cookie::remove(request,
                                     kUserIdentifier,
                                     "/",
                                     pResponse);
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return accountsMapping().localUsername(userIdentifier);
}

bool mainPageFilter(const http::Request& request,
                    http::Response* pResponse)
{
   // check for user identity, if we have one then allow the request to proceed
   std::string userIdentifier = getUserIdentifier(request);
   if (userIdentifier.empty())
   {
      // otherwise redirect to sign-in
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
   if (!auth::csrf::validateCSRFForm(request, pResponse))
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

   // redirect to login page
   redirectToLoginPage(request,
                       "", // default app uri
                       "", // no error message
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
                const std::string& msg)
{
   http::Response response;
   redirectToLoginPage(pConn->request(), authState.appUri, msg, &response);
   pConn->writeResponse(response);
}

void writeInvalidResponse(boost::shared_ptr<core::http::AsyncConnection> pConn,
                          const AuthState& authState,
                          const http::Response& response,
                          const ErrorLocation& errorLocation)
{
   std::string msg = "Invalid response returned from Google";
   core::log::logErrorMessage(msg + " " + response.body(), errorLocation);
   writeError(pConn, authState, msg);
}

void handleGoogleError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                       const AuthState& authState,
                       Error error)
{
   LOG_ERROR(error);
   std::string msg = "Error communicating with Google: " + error.summary();
   writeError(pConn, authState, msg);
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
      if (json::parse(response.body(), &jsonBody) &&
          json::isType<json::Object>(jsonBody))
      {
         handler(pConn, authState, jsonBody.get_obj());
      }
      else
      {
         writeInvalidResponse(pConn, authState, response, ERROR_LOCATION);
      }
   }
   else
   {
      boost::format fmt("Unexpected status (%1%) returned from Google");
      std::string msg = boost::str(fmt % response.statusCode());
      LOG_ERROR_MESSAGE(msg + ": " + response.body());
      writeError(pConn, authState, msg);
   }
}

void setUserIdentifier(const std::string& userIdentifier,
                       bool staySignedIn,
                       const http::Request& request,
                       http::Response* pResponse)
{
   // the user will always need to login again after this many days
   // (even if they keep their browser open and/or specify that they
   // should stay signed in)
   int staySignedInDays = server::options().authStaySignedInDays();

   // optional persistance beyond the browser session
   boost::optional<boost::gregorian::days> expiry;
   if (staySignedIn)
      expiry = boost::gregorian::days(staySignedInDays);
   else
      expiry = boost::none;

   // set the cookie
   core::http::secure_cookie::set(kUserIdentifier,
                                  userIdentifier,
                                  request,
                                  boost::posix_time::hours(24 * staySignedInDays),
                                  expiry,
                                  "/",
                                  pResponse,
                                  options().getOverlayOption("ssl-enabled") == "1");

   // add cross site request forgery detection cookie
   auth::csrf::setCSRFTokenCookie(request, expiry, "", pResponse);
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
         // notify monitor of login
         using namespace monitor;
         client().logEvent(Event(kAuthScope,
                                 kAuthLoginEvent,
                                 "",
                                 localUsername));

         // set login cookie
         http::Response response;
         setUserIdentifier(email,
                           authState.staySignedIn,
                           pConn->request(),
                           &response);

         // redirect
         response.setMovedTemporarily(pConn->request(), authState.appUri);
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

         writeError(pConn, authState, "Unauthorized user: " + email);
      }
   }
   else
   {
      LOG_ERROR(error);
      writeError(pConn, authState, "Invalid response from Google");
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
      writeError(pConn, authState, "Invalid response from Google");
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
      writeError(pConn, authState, "");
   }
   // unexpected reply
   else
   {
      std::string msg = "Unexpected authentication response from Google";
      LOG_ERROR_MESSAGE(msg + ": " + request.uri());
      writeError(pConn, authState, msg);
   }
}

void googleSignIn(const core::http::Request& request,
                  core::http::Response* pResponse)
{
   // encode state
   std::string appUri = request.formFieldValue("appUri");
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
   pResponse->setMovedTemporarily(request, url);
}

void signIn(const core::http::Request& request,
            core::http::Response* pResponse)
{
   // clear cookies
   removeUserIdentifier(request, pResponse);

   // get the path to the login file
   Options& options = server::options();
   FilePath wwwPath(options.wwwLocalPath());
   FilePath signInFilePath = wwwPath.complete(
                                    "templates/google-oauth-sign-in.htm");

   // setup template variables
   std::string error = request.queryParamValue(kErrorMessage);
   std::map<std::string,std::string> variables ;
   if (!error.empty())
   {
      variables[kErrorDisplay] = "block";
      variables[kErrorMessage] = error ;
   }
   else
   {
      variables[kErrorDisplay] = "none";
      variables[kErrorMessage] = "";
   }

   // get the application uri the user was on the way to (default to
   // root location if it isn't specified)
   variables[kAppUri] = request.queryParamValue(kAppUri);

   // include custom login page html
   variables[kLoginPageHtml] = server::options().authLoginPageHtml();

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
      gaHandler.getUserIdentifier = getUserIdentifier;
      gaHandler.userIdentifierToLocalUsername = userIdentifierToLocalUsername;
      gaHandler.mainPageFilter = mainPageFilter;
      gaHandler.signInThenContinue = signInThenContinue;
      gaHandler.refreshCredentialsThenContinue = refreshCredentialsThenContinue;
      gaHandler.signIn = signIn;
      gaHandler.signOut = signOut;
      auth::handler::registerHandler(gaHandler);

      // add google specific handlers
      uri_handlers::addBlocking("/" kAuthGoogleSignIn, googleSignIn);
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
