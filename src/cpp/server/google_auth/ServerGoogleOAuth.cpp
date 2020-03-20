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

#include <core/Settings.hpp>
#include <core/FileSerializer.hpp>

#include <core/http/URL.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>

#include <shared_core/json/Json.hpp>

#include <server/ServerLicense.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerAuthCommon.hpp>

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

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return accountsMapping().localUsername(userIdentifier);
}

void writeError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                const LoginState& loginState,
                ErrorType error)
{
   http::Response response;
   redirectToLoginPage(pConn->request(), &response, loginState.appUri, error);
   pConn->writeResponse(response);
}

void handleGoogleError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                       const LoginState& loginState,
                       Error error)
{
   LOG_ERROR(error);
   writeError(pConn, loginState, kErrorGoogleCommunication);
}
typedef boost::function<void(
            boost::shared_ptr<core::http::AsyncConnection>,
            const LoginState&,
            const core::json::Object&)> GoogleJsonResponseHandler;

void handleGoogleJsonResponse(
                  boost::shared_ptr<core::http::AsyncConnection> pConn,
                  const LoginState& loginState,
                  const core::http::Response& response,
                  const GoogleJsonResponseHandler& handler)
{
   if (response.statusCode() == http::status::Ok)
   {
      json::Value jsonBody;
      if (!jsonBody.parse(response.body()) &&
          json::isType<json::Object>(jsonBody))
      {
         handler(pConn, loginState, jsonBody.getObject());
      }
      else
      {
         core::log::logErrorMessage(
            loginErrorMessage(kErrorGoogleInvalid) + ": " + response.body(),
                              ERROR_LOCATION);
         writeError(pConn, loginState, kErrorGoogleInvalid);
      }
   }
   else
   {
      LOG_ERROR_MESSAGE(loginErrorMessage(kErrorGoogleStatus) + " "
                        "(" + safe_convert::numberToString(response.statusCode()) + ")" +
                        ": " + response.body());
      writeError(pConn, loginState, kErrorGoogleStatus);
   }
}

void handleGoogleUserEmailResponse(
                  boost::shared_ptr<core::http::AsyncConnection> pConn,
                  const LoginState& loginState,
                  const core::json::Object& jsonObject)
{
   std::string email;
   Error error = core::json::readObject(jsonObject, "email", email);
   if (!error)
   {
      // convert to local username and verify the user is valid
      std::string localUsername = userIdentifierToLocalUsername(email);

      auth::common::doSignIn(pConn->request(),
                           &pConn->response(),
                           localUsername,
                           loginState.appUri,
                           loginState.staySignedIn);
      pConn->writeResponse(&pConn->response());
   }
   else
   {
      LOG_ERROR(error);
      writeError(pConn, loginState, kErrorGoogleInvalid);
   }
}

void handleGoogleAccessTokenResponse(
                  boost::shared_ptr<core::http::AsyncConnection> pConn,
                  const LoginState& loginState,
                  const core::json::Object& jsonObject)
{
   std::string accessToken;
   Error error = core::json::readObject(jsonObject,
                                        "access_token", accessToken);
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
      pClient->execute(bind(handleGoogleJsonResponse, pConn, loginState, _1,
                            handleGoogleUserEmailResponse),
                       bind(handleGoogleError, pConn, loginState, _1));
   }
   else
   {
      LOG_ERROR(error);
      writeError(pConn, loginState, kErrorGoogleInvalid);
   }
}

void googleOAuthCallback(boost::shared_ptr<core::http::AsyncConnection> pConn)
{
   // alias request
   const http::Request& request = pConn->request();

   // get the state (appUri and remember me)
   LoginState loginState = parseLoginState(request.queryParamValue("state"));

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
      pClient->execute(bind(handleGoogleJsonResponse, pConn, loginState, _1,
                            handleGoogleAccessTokenResponse),
                       bind(handleGoogleError, pConn, loginState, _1));
   }
   // user cancelled
   else if (!error.empty())
   {
      writeError(pConn, loginState, kErrorNone);
   }
   // unexpected reply
   else
   {
      LOG_ERROR_MESSAGE(loginErrorMessage(kErrorGoogleAuthResponse) + ": " + request.uri());
      writeError(pConn, loginState, kErrorGoogleAuthResponse);
   }
}

void googleSignIn(boost::shared_ptr<core::http::AsyncConnection> pConn)
{
   const http::Request& request = pConn->request();
   http::Response& response = pConn->response();

   // get the state (appUri and remember me)
   LoginState loginState = getLoginState(request, pConn->originalUri(), kAuthGoogleSignIn);
   std::string state = loginStateToString(loginState);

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
   // return login (processing template)
   const std::string& templatePath = "templates/google-oauth-sign-in.htm";
   auth::common::signIn(request, pResponse, templatePath, kAuthGoogleSignIn);
}

bool isConfigured()
{
   return clientSecretPath().exists();
}

} // anonymous namespace

Error initialize()
{
   if (server::getServerBoolOption(kAuthGoogleAccounts) && isConfigured())
   {
      // license check
      if (!server::license::isProfessionalEdition())
      {
         LOG_WARNING_MESSAGE(
            "Google authentication using the " + std::string(kAuthGoogleAccounts) +
            " option has been specified however this version of RStudio"
            " server does not support Google authentication. Falling back to"
            " standard authentication.");
         return Success();
      }
      // initialize the client secret (need do do this while
      // we are root since the secret may have tight permissions)
      clientSecret();

      // register ourselves as the auth handler
      server::auth::handler::Handler gaHandler;
      gaHandler.getUserIdentifier = boost::bind(auth::common::getUserIdentifier, _1);
      gaHandler.userIdentifierToLocalUsername = userIdentifierToLocalUsername;
      gaHandler.mainPageFilter = boost::bind(auth::common::mainPageFilter, _1, _2, auth::common::getUserIdentifier);
      gaHandler.signInThenContinue = auth::common::signInThenContinue;
      gaHandler.refreshCredentialsThenContinue = auth::common::refreshCredentialsThenContinue;
      gaHandler.signIn = signIn;
      gaHandler.signOut = boost::bind(auth::common::signOut, _1, _2, auth::common::getUserIdentifier, auth::handler::kSignIn);
      gaHandler.refreshAuthCookies = boost::bind(auth::common::setSignInCookies, _1, _2, _3, _4, true);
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
