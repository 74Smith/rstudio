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
                       bool secureCookie)
{
   // set a cookie that is tied to the specific user list we have written
   // if the user list ever has conflicting changes (e.g. a user is locked),
   // the user will be forced to sign back in
   if (server::options().authTimeoutMinutes() == 0)
   {
      int staySignedInDays = server::options().authStaySignedInDays();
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

   }
   else
   {
      core::http::secure_cookie::set(kUserListCookie,
                                     auth::handler::overlay::getUserListCookieValue(),
                                     request,
                                     boost::posix_time::minutes(server::options().authTimeoutMinutes()),
                                     boost::optional<boost::gregorian::days>(),
                                     "/",
                                     pResponse,
                                     secureCookie);
   }
}

void setAuthCookie(const core::http::Request& request,
                   const std::string& username,
                   http::Response* pResponse)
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

   setUserListCookie(request, pResponse, secureCookie);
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

void writeResponse(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                   const http::Response& response)
{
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
      handler.refreshAuthCookies = boost::bind(setAuthCookie, _1, _2, _4);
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
