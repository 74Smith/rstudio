/*
 * ServerSAMLAuth.cpp
 *
 * Copyright (C) 2009-20 by RStudio, Inc.
 *
 */

#include "ServerSAMLAuth.hpp"

#include <boost/shared_ptr.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <shared_core/Error.hpp>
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
#include <server/auth/ServerAuthHandler.hpp>

#define kSamlSocket "saml.socket"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace saml_auth {

namespace {

void redirectToSignInPage(const http::Request& request,
                          http::Response* pResponse)
{
   // clear any existing auth cookie to ensure that invalid auth cookies
   // are not resent continuously by the browser
   core::http::secure_cookie::remove(request,
                                     kUserIdCookie,
                                     "/",
                                     pResponse,
                                     boost::algorithm::starts_with(request.absoluteUri(), "https"));

   pResponse->setMovedTemporarily(
                     request,
                     server::getServerStringOption(kAuthSamlSignInUrl));
}

void setUserListCookie(const core::http::Request& request,
                       http::Response* pResponse,
                       bool secureCookie,
                       bool reuseCsrf = false)
{
   std::string csrfToken = reuseCsrf ? request.cookieValue(kCSRFTokenCookie) : std::string();
   bool staySignedIn = false;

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

   setUserListCookie(request, pResponse, secureCookie, reuseCsrf);
}

std::string getUserIdentifier(const http::Request& request, http::Response* pResponse)
{
   return core::http::secure_cookie::readSecureCookie(request, kUserIdCookie);
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return userIdentifier;
}

bool mainPageFilter(const http::Request& request, http::Response* pResponse)
{
   // check for user identity, if we have one then allow the request to proceed
   std::string userIdentifier = getUserIdentifier(request, pResponse);
   if (userIdentifier.empty())
   {
      redirectToSignInPage(request, pResponse);
      return false;
   }
   return true;
}

void signInThenContinue(const core::http::Request& request,
                        core::http::Response* pResponse)
{
   redirectToSignInPage(request, pResponse);
}

void refreshCredentialsThenContinue(
            boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   redirectToSignInPage(pConnection->request(),
                        &(pConnection->response()));
   pConnection->writeResponse();
}

void signIn(const http::Request& request, http::Response* pResponse)
{
   redirectToSignInPage(request, pResponse);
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

   redirectToSignInPage(request, pResponse);
}

} // anonymous namespace

void showErrorPage(const std::string& userIdentifier,
                   const std::string& errorDescription,
                   const std::string& errorMessage,
                   int statusCode,
                   const core::http::Request& request,
                   core::http::Response& response)
{
   std::ostringstream os;
   std::map<std::string, std::string> vars;
   vars["username"] = request.headerValue(userIdentifier);
   vars["error_message"] = errorMessage;
   vars["error_description"] = errorDescription;
   vars["request_uri"] = string_utils::jsLiteralEscape(request.uri());

   FilePath errorTemplate = FilePath(server::options().wwwLocalPath()).completeChildPath("error.htm");
   core::Error err = core::text::renderTemplate(errorTemplate, vars, os);
   if (err)
   {
      // if we cannot display the error page
      // simply display the textual representation of the error
      // note: this should never happen in a proper deployment
      response.setError(http::status::InternalServerError, errorMessage);
      return;
   }

   std::string body = os.str();

   response.setStatusCode(statusCode);
   response.setContentType("text/html");
   response.setBodyUnencoded(body);
}

void writeResponse(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                   const http::Response& response)
{
   const std::string url = ptrConnection->request().uri();
   if (boost::algorithm::ends_with(url, "/saml")) {
      if (response.statusCode() == http::status::Ok) {
         http::Response newResponse;
         json::Value samlResponse;
         if (samlResponse.parse(response.body()) ||
            !json::isType<json::Object>(samlResponse))
         {
            LOG_ERROR_MESSAGE("Invalid json for SAML: " + response.body());
            showErrorPage("<unknown>", "Failed to login", "Invalid SSO response: " + response.body(),
                        http::status::InternalServerError, ptrConnection->request(), newResponse);
         } else {
            json::Object saml = samlResponse.getObject();
            json::Object attributes = saml["attributes"].getObject();
            std::string username = attributes["Username"].getString();
            setAuthCookie(ptrConnection->request(), username, &newResponse);

            // redirect
            newResponse.setMovedTemporarily(ptrConnection->request(), "/home");
            newResponse.addHeader(kRStudioNoTransformRedirect, "1");
         }
         ptrConnection->writeResponse(newResponse);
         return;
      }
   }
   ptrConnection->writeResponse(response);
}

void proxySamlRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // create async client
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ptrConnection->ioService(), serverTmpDir().completeChildPath(kSamlSocket)));

   pClient->request().assign(ptrConnection->request());

   // execute
   pClient->execute(
        boost::bind(writeResponse,ptrConnection, _1),
        boost::bind(&http::AsyncConnection::writeError, ptrConnection, _1));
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
      handler.refreshAuthCookies = boost::bind(setAuthCookie, _1, _2, _4, true);
      auth::handler::registerHandler(handler);

      // add uri handlers
      uri_handlers::add("/saml", proxySamlRequest);
      uri_handlers::add("/saml/metadata", proxySamlRequest);
      uri_handlers::add("/saml/acs", proxySamlRequest);

      // args
      std::vector<std::string> args;

      // environment
      core::system::Options environment;

      // register
      FilePath samlPath = getServerPathOption(kSamlPath);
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
