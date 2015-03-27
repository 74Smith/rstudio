/*
 * ServerProxyAuth.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ServerProxyAuth.hpp"

#include <boost/shared_ptr.hpp>

#include <core/Error.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/AsyncConnection.hpp>

#include <server/ServerLicense.hpp>
#include <server/ServerSessionManager.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerAuthHandler.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace proxy_auth {

namespace {

void redirectToSignInPage(const http::Request& request,
                          http::Response* pResponse)
{
   pResponse->setMovedTemporarily(
                     request,
                     server::getServerStringOption(kAuthProxySignInUrl));
}

std::string getUserIdentifier(const core::http::Request& request)
{
   std::string header = server::options().getOverlayOption(kAuthProxyUserHeader);
   std::string usernameHeader = request.headerValue(header);
   std::size_t pos = usernameHeader.find_first_of('/');
   return usernameHeader.substr(0, pos);
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return userIdentifier;
}

bool mainPageFilter(const http::Request& request, http::Response* pResponse)
{
   // check for user identity, if we have one then allow the request to proceed
   std::string userIdentifier = getUserIdentifier(request);
   if (userIdentifier.empty())
   {
      redirectToSignInPage(request, pResponse);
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


void signOut(const http::Request& request, http::Response* pResponse)
{
   redirectToSignInPage(request, pResponse);
}

void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   pProfile->config.environment.push_back(
      std::make_pair("RSTUDIO_AUTH_USER_HEADER",
                     options().getOverlayOption(kAuthProxyUserHeader)));
}

} // anonymous namespace


Error initialize()
{
   // register ourselves as the auth handler if requested
   if (server::getServerBoolOption(kAuthProxy))
   {
      // license check
      if (!server::license::isProfessionalEdition())
      {
         LOG_WARNING_MESSAGE(
           "SSO authentication using the " + std::string(kAuthProxy) +
           " option has been specified however this version of RStudio"
           " server does not support SSO authentication. Falling back to"
           " standard authentication.");
         return Success();
      }

      // session launch profile filter to add name of header to environment
      sessionManager().addSessionLaunchProfileFilter(sessionProfileFilter);

      // register auth handlers
      server::auth::handler::Handler handler;
      handler.getUserIdentifier = getUserIdentifier;
      handler.userIdentifierToLocalUsername = userIdentifierToLocalUsername;
      handler.mainPageFilter = mainPageFilter;
      handler.signInThenContinue = signInThenContinue;
      handler.refreshCredentialsThenContinue = refreshCredentialsThenContinue;
      handler.signIn = signIn;
      handler.signOut = signOut;
      auth::handler::registerHandler(handler);
   }

   return Success();
}


} // namespace proxy_auth
} // namespace server
} // namespace rstudio
