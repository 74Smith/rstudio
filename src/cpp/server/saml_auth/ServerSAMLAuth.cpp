/*
 * ServerSAMLAuth.cpp
 *
 * Copyright (C) 2009-20 by RStudio, PBC
 *
 */

#include "ServerSAMLAuth.hpp"

#include <boost/shared_ptr.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <shared_core/Error.hpp>
#include <core/http/URL.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/CSRFToken.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/system/Crypto.hpp>
#include <core/DateTime.hpp>
#include <core/RegexUtils.hpp>
#include <core/text/TemplateFilter.hpp>

#include <monitor/MonitorClient.hpp>
#include <session/SessionConstants.hpp>

#include <server/ServerProcessMonitor.hpp>
#include <server/ServerConstants.hpp>
#include <server/ServerLicense.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerSessionManager.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerValidateUser.hpp>
#include <server/auth/ServerAuthHandler.hpp>

#include "SAMLConstants.hpp"
#include "../ServerLoginPages.hpp"

#define kServerSamlSecretEnvVar     "RS_SERVER_SAML_SECRET"
#define kServerSamlSocketPathEnvVar "RS_SERVER_SAML_SOCKET_PATH"
#define kServerSamlSocket           "rserver-saml.socket"
#define kAuthSamlSignIn             "auth-saml-sign-in"
#define kAppUri                     "appUri"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace saml_auth {

namespace {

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

void redirectToLoginPage(const http::Request& request,
                         const std::string& appUri,
                         ErrorType error,
                         http::Response* pResponse)
{
   pResponse->setMovedTemporarily(
                         request,
                         applicationSignInPath(appUri, error));
}

void writeError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                const AuthState& authState,
                ErrorType error)
{
   http::Response response;
   redirectToLoginPage(pConn->request(), authState.appUri, error, &response);
   pConn->writeResponse(response);
}

void setUserListCookie(const core::http::Request& request,
                       http::Response* pResponse,
                       bool secureCookie,
                       bool staySignedIn,
                       bool reuseCsrf = false)
{
   std::string csrfToken = reuseCsrf ? request.cookieValue(kCSRFTokenCookie) : std::string();

   // set a cookie that is tied to the specific user list we have written
   // if the user list ever has conflicting changes (e.g. a user is locked),
   // the user will be forced to sign back in
   if (server::options().authTimeoutMinutes() == 0)
   {
      // legacy auth expiration - users do not idle
      // and stay signed in for multiple days
      // not very secure, but maintained for those users that want this
      // optional persistance beyond the browser session
      int staySignedInDays = server::options().authStaySignedInDays();
      boost::optional<boost::gregorian::days> expiry;
      if (staySignedIn)
         expiry = boost::gregorian::days(staySignedInDays);
      else
         expiry = boost::none;

      core::http::secure_cookie::set(kUserListCookie,
                                     auth::handler::overlay::getUserListCookieValue(),
                                     request,
                                     boost::posix_time::time_duration(24*staySignedInDays,
                                                                      0,
                                                                      0,
                                                                      0),
                                     boost::optional<boost::gregorian::days>(),
                                     "/",
                                     pResponse,
                                     secureCookie);

      // add cross site request forgery detection cookie
      core::http::setCSRFTokenCookie(request, expiry, csrfToken, secureCookie, pResponse);
   }
   else
   {
      // new auth expiration - users are forced to sign in
      // after being idle for authTimeoutMinutes amount
      boost::optional<boost::posix_time::time_duration> expiry;
      if (staySignedIn)
         expiry = boost::posix_time::minutes(server::options().authTimeoutMinutes());
      else
         expiry = boost::none;

      core::http::secure_cookie::set(kUserListCookie,
                                     auth::handler::overlay::getUserListCookieValue(),
                                     request,
                                     boost::posix_time::minutes(server::options().authTimeoutMinutes()),
                                     boost::optional<boost::gregorian::days>(),
                                     "/",
                                     pResponse,
                                     secureCookie);

      // add cross site request forgery detection cookie
      core::http::setCSRFTokenCookie(request, expiry, csrfToken, secureCookie, pResponse);
   }
}

void setAuthCookie(const core::http::Request& request,
                   const std::string& username,
                   bool staySignedIn,
                   http::Response* pResponse,
                   bool reuseCsrf = false)
{
   bool secureCookie = options().authCookiesForceSecure() ||
                       options().getOverlayOption("ssl-enabled") == "1" ||
                       boost::algorithm::starts_with(request.absoluteUri(), "https");

   core::http::secure_cookie::set(kUserIdCookie,
                                  username,
                                  request,
                                  boost::posix_time::minutes(server::options().authTimeoutMinutes()),
                                  boost::optional<boost::posix_time::time_duration>(),
                                  "/",
                                  pResponse,
                                  secureCookie);

   setUserListCookie(request, pResponse, secureCookie, staySignedIn, reuseCsrf);
}

std::string getUserIdentifier(const http::Request& request, http::Response* pResponse)
{
   return core::http::secure_cookie::readSecureCookie(request, kUserIdCookie);
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return userIdentifier;
}

bool mainPageFilter(const http::Request& request,
                    http::Response* pResponse)
{
   // check for user identity, if we have one then allow the request to proceed
   std::string userIdentifier = getUserIdentifier(request, pResponse);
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

void removeUserIdentifier(const http::Request& request,
                          http::Response* pResponse)
{
   core::http::secure_cookie::remove(request,
                                     kUserIdCookie,
                                     "/",
                                     pResponse,
                                     boost::algorithm::starts_with(request.absoluteUri(), "https"));

   if (options().authTimeoutMinutes() > 0)
   {
      core::http::secure_cookie::remove(request,
                                        kPersistAuthCookie,
                                        "/",
                                        pResponse,
                                        boost::algorithm::starts_with(request.absoluteUri(), "https"));
   }
}

void signIn(const core::http::Request& request,
            core::http::Response* pResponse)
{
   // clear cookies
   removeUserIdentifier(request, pResponse);

   // get the path to the login file
   Options& options = server::options();
   FilePath wwwPath(options.wwwLocalPath());
   FilePath signInFilePath = wwwPath.completePath(
                                    "templates/saml-auth-sign-in.htm");

   // setup template variables
   std::map<std::string,std::string> variables;
   fillLoginFields(request, &variables); 

   // return login (processing template)
   pResponse->setNoCacheHeaders();
   text::TemplateFilter templateFilter(variables);
   pResponse->setFile(signInFilePath, request, templateFilter);
   pResponse->setContentType("text/html");
}

void signOut(const core::http::Request& request,
             core::http::Response* pResponse)
{
   // validate sign-out request
   if (!core::http::validateCSRFForm(request, pResponse))
      return;

   // register logout with monitor if we have the username
   std::string userIdentifier = getUserIdentifier(request, pResponse);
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

} // anonymous namespace

ErrorType checkUser(const std::string& username) {
    // ensure user is valid
    if (!server::auth::validateUser(username))
    {
       // notify monitor of failed login
       using namespace monitor;
       client().logEvent(Event(kAuthScope,
                               kAuthLoginFailedEvent,
                               "",
                               username));

       return kErrorUserUnauthorized;
    }

    // ensure user is not throttled from logging in
    if (auth::handler::isUserSignInThrottled(username))
    {
       // TODO: New error event
       return kErrorServer;
    }

    // ensure user is licensed to use the product
    bool isLicensed = false;
    Error error = auth::handler::overlay::isUserLicensed(username, &isLicensed);
    if (error)
    {
       // TODO: New error event
       return kErrorUserLicenseSystemUnavailable;
    }

    if (!isLicensed)
    {
       // TODO: New error event
       return kErrorUserLicenseLimitReached;
    }
    return kErrorNone;
}

void writeResponse(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                   const http::Response& response)
{
   const http::URL url(ptrConnection->request().absoluteUri());
   std::string path, query;
   url.split(&path, &query);
   if (response.contentType() != "application/json")
   {
      ptrConnection->writeResponse(response);
      return;
   }
   
   json::Value samlResponse;
   if (samlResponse.parse(response.body()) ||
      !json::isType<json::Object>(samlResponse) ||
      !samlResponse.getObject().hasMember("attributes") ||
      !samlResponse.getObject().hasMember("state") ||
      !samlResponse.getObject().hasMember("error"))
   {
      LOG_ERROR_MESSAGE("Invalid JSON response for SAML: " + response.body());
      writeError(ptrConnection, AuthState{}, kErrorSamlInvalid);
      return;
   }
   
   json::Object saml = samlResponse.getObject();
   std::string samlError = saml["error"].getString();
   if (!samlError.empty())
   {
      AuthState state;
      LOG_ERROR_MESSAGE("SAML failed with error: " + samlError);
      writeError(ptrConnection, state, kErrorSamlBadStatus);
      return;
   }

   std::string samlState = saml["state"].getString();
   AuthState state = parseState(samlState);
   json::Object attributes = saml["attributes"].getObject();
   std::string usernameAttribute = getServerStringOption(kAuthSamlSpAttributeUsername);
   if (!attributes.hasMember(usernameAttribute))
   {
      AuthState state;
      LOG_ERROR_MESSAGE("Configured username attribute is not present in the SAML assertion: " + usernameAttribute);
      writeError(ptrConnection, state, kErrorSamlNoUser);
      return;
   }

   std::string username = attributes[usernameAttribute].getString();
   ErrorType error = checkUser(username);
   if (error != kErrorNone)
   {
       writeError(ptrConnection, state, error);
       return;
   }

   // notify monitor of login
   using namespace monitor;
   client().logEvent(Event(kAuthScope,
                           kAuthLoginEvent,
                           "",
                           username));

   // redirect
   http::Response newResponse;
   setAuthCookie(ptrConnection->request(), username, state.staySignedIn, &newResponse);
   newResponse.setMovedTemporarily(ptrConnection->request(), "/" + state.appUri);
   newResponse.addHeader(kRStudioNoTransformRedirect, "1");
   ptrConnection->writeResponse(newResponse);
}

std::string buildBaseUrl(const http::Request& request)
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

   std::string overrideBaseUri = options().getOverlayOption(kAuthSamlSpBaseUri);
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
   return baseURL;
}

void proxySamlRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection, const std::string& samlSecret)
{
   // create async client
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ptrConnection->ioService(),
       serverTmpDir().completeChildPath(kServerSamlSocket)));

   pClient->request().assign(ptrConnection->request());
   pClient->request().addHeader("X-Saml-Secret", samlSecret);
   pClient->request().addHeader("X-Saml-Base-Uri", buildBaseUrl(ptrConnection->request()));   

   // execute
   pClient->execute(
        boost::bind(writeResponse, ptrConnection, _1),
        boost::bind(&http::AsyncConnection::writeError, ptrConnection, _1));
}

void samlSignIn(boost::shared_ptr<core::http::AsyncConnection> pConn)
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
   boost::replace_all(originalUri, kAuthSamlSignIn, appUri);
   http::URL uri(originalUri);
   appUri = uri.path();

   // again, we need to trim off preceding / characters
   boost::trim_left_if(appUri, boost::is_any_of("/"));

   std::string staySignedIn = request.formFieldValue("staySignedIn");
   if (staySignedIn != "1")
      staySignedIn = "0";
   std::string state = staySignedIn + ":" + appUri;

   // build query string
   core::http::Fields queryParams;
   queryParams.push_back(std::make_pair("state", state));
    std::string queryString;
   core::http::util::buildQueryString(queryParams, &queryString);

   // build url
   std::string url = "/saml?" + queryString;

   // redirect
   response.setMovedTemporarily(request, url);
   pConn->writeResponse();
}

Error initialize()
{
   // register ourselves as the auth handler if requested
   if (server::getServerBoolOption(kAuthSaml))
   {
      // license check
      if (!server::license::isProfessionalEdition())
      {
         LOG_WARNING_MESSAGE(
           "SSO authentication using the " + std::string(kAuthSaml) +
           " option has been specified however this version of RStudio"
           " server does not support SSO authentication. Falling back to"
           " standard authentication.");
         return Success();
      }

      // register auth handlers
      server::auth::handler::Handler handler;
      handler.getUserIdentifier = getUserIdentifier;
      handler.userIdentifierToLocalUsername = userIdentifierToLocalUsername;
      handler.mainPageFilter = mainPageFilter;
      handler.signInThenContinue = signInThenContinue;
      handler.refreshCredentialsThenContinue = refreshCredentialsThenContinue;
      handler.signIn = signIn;
      handler.signOut = signOut;
      handler.refreshAuthCookies = boost::bind(setAuthCookie, _1, _2, _3, _4, true);
      auth::handler::registerHandler(handler);

      std::string samlSecret = core::system::generateUuid();

      // add uri handlers
      uri_handlers::add("/" kAuthSamlSignIn, samlSignIn);
      uri_handlers::add("/saml", boost::bind(proxySamlRequest, _1, samlSecret));

      // args
      std::vector<std::string> args;
      core::FilePath metadataPath = getServerPathOption(kAuthSamlMetadataPath);
      if (!metadataPath.isEmpty())
      {
         args.push_back("--idp-metadata-path");
         args.push_back(metadataPath.getAbsolutePath());
      }
      std::string url = getServerStringOption(kAuthSamlMetadataUrl);
      if (!url.empty())
      {
         args.push_back("--idp-metadata-url");
         args.push_back(url);
      }
      std::string entityId = getServerStringOption(kAuthSamlIdpEntityId);
      if (!entityId.empty())
      {
         args.push_back("--idp-entity-id");
         args.push_back(entityId);
      }
      std::string ssoUrl = getServerStringOption(kAuthSamlIdpSsoUrl);
      if (!ssoUrl.empty())
      {
         args.push_back("--idp-sso-url");
         args.push_back(ssoUrl);
      }
      core::FilePath signCert = getServerPathOption(kAuthSamlIdpSignCertPath);
      if (!signCert.isEmpty())
      {
         args.push_back("--idp-signing-cert-path");
         args.push_back(signCert.getAbsolutePath());
      }
      if (getServerBoolOption(kAuthSamlIdpPostBinding))
      {
         args.push_back("--idp-post-binding");
      }
      if (getServerBoolOption(kAuthSamlDebug))
      {
         args.push_back("--debug");
      }
      std::string ssoInit = getServerStringOption(kAuthSamlSsoInitiation);
      if (!ssoInit.empty())
      {
         args.push_back("--sso-initiation");
         args.push_back(ssoInit);
      }
      core::FilePath encryptionKey = getServerPathOption(kAuthSamlSpEncryptionKeyPath);
      if (!encryptionKey.isEmpty())
      {
         args.push_back("--sp-encryption-key-path");
         args.push_back(encryptionKey.getAbsolutePath());
      }
      core::FilePath encryptionCert = getServerPathOption(kAuthSamlSpEncryptionCertPath);
      if (!encryptionKey.isEmpty())
      {
         args.push_back("--sp-encryption-cert-path");
         args.push_back(encryptionCert.getAbsolutePath());
      }
      std::string nameIdFormat = getServerStringOption(kAuthSamlSpNameIdFormat);
      if (!nameIdFormat.empty())
      {
         args.push_back("--sp-name-id-format");
         args.push_back(nameIdFormat);
      }

      // environment
      core::system::Options environment;
      environment.push_back(std::make_pair(
                                 kServerSamlSocketPathEnvVar,
                                 serverTmpDir().completeChildPath(kServerSamlSocket).getAbsolutePath()));
      environment.push_back(std::make_pair(
                                 kServerSamlSecretEnvVar,
                                 samlSecret));                                 

      // register
      FilePath samlPath = getServerPathOption(kAuthSamlBinPath);
      processMonitor().registerProcess(samlPath,
                                       args,
                                       environment,
                                       false);
   }

   return Success();
}

} // namespace saml_auth
} // namespace server
} // namespace rstudio
