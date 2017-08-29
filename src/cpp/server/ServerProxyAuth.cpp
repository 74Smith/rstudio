/*
 * ServerProxyAuth.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ServerProxyAuth.hpp"

#include <boost/shared_ptr.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <core/Error.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/system/Crypto.hpp>

#include <session/SessionConstants.hpp>

#include <server/ServerLicense.hpp>
#include <server/ServerSessionManager.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureCookie.hpp>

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

bool parseHeaderRewriteRule(std::string rule,
                            boost::regex* pRuleRegex,
                            std::string* pReplacement,
                            std::string* pErrMsg)
{
   // trim before parsing
   boost::algorithm::trim(rule);

   // find last space
   size_t pos = rule.find_last_of(' ');
   if (pos == std::string::npos)
   {
      *pErrMsg = "User header rewrite rule doesn't include replacement string";
      return false;
   }

   std::string regex = rule.substr(0, pos);
   try
   {
      *pRuleRegex = boost::regex(regex);
   }
   catch(std::exception e)
   {
      *pErrMsg = std::string("Invalid regex in header rewrite rule: ") + e.what();
      return false;
   }

   *pReplacement = rule.substr(pos + 1);

   return true;
}

std::string getUserIdentifier(const core::http::Request& request)
{
   // get the header
   std::string header = server::options().getOverlayOption(kAuthProxyUserHeader);
   std::string usernameHeader = request.headerValue(header);

   // apply re-write rule if we have one
   std::string rewriteRule = server::options().getOverlayOption(kAuthProxyUserHeaderRewrite);
   if (!rewriteRule.empty())
   {
      boost::regex re;
      std::string replacement;
      std::string errMsg;
      if (parseHeaderRewriteRule(rewriteRule, &re, &replacement, &errMsg))
         usernameHeader = boost::regex_replace(usernameHeader, re, replacement);
   }

   // take content prior to any slash
   std::size_t pos = usernameHeader.find_first_of('/');
   return usernameHeader.substr(0, pos);
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return userIdentifier;
}

bool isMessageSigned(const http::Request& request)
{
   std::string messageSignature = request.headerValue("X-Proxy-Signature");
   if (messageSignature.empty())
      return false;

   // compute hmac for the message
   std::vector<unsigned char> hmac;
   Error error = core::system::crypto::HMAC_SHA2(request.body(), auth::secure_cookie::getKey(), &hmac);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // base 64 encode it
   std::string signature;
   error = core::system::crypto::base64Encode(hmac, &signature);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // ensure that the calculated signature matches that on the message
   if (messageSignature != signature)
   {
      LOG_ERROR(systemError(boost::system::errc::permission_denied,
                            "Proxy auth calculated signature does not match supplied signature",
                            ERROR_LOCATION));
      return false;
   }

   return true;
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
      if (server::getServerBoolOption(kAuthProxyRequireHmac))
      {
         // verify signature on the message - if it's invalid, redirect to the sign-in page
         // the possibility for infinite redirects exists if the proxy auth server does not properly sign
         // its messages - log a warning in this case
         if (!isMessageSigned(request))
         {
            LOG_WARNING_MESSAGE("Request received for user " + userIdentifier +
                                " contained proxy auth header but an invalid signature. Please ensure proxy " +
                                " is correctly signing messages.");
            redirectToSignInPage(request, pResponse);
            return false;
         }
      }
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

std::string userIdentityDisplay(const std::string& username,
                                const std::string& defaultDisplay)
{
   std::size_t pos = username.find_first_of('/');
   if (pos != std::string::npos)
   {
      std::string displayName = username.substr(pos + 1);
      if (!displayName.empty())
         return displayName;
   }

   return defaultDisplay;
}

void sessionProxyRequestFilter(core::http::Request* pRequest)
{
   // get the default user identifier
   std::string defaultUserDisplay = getUserIdentifier(*pRequest);

   // get the auth proxy user header name
   std::string userHeader = options().getOverlayOption(kAuthProxyUserHeader);

   // get the value of the header
   std::string user = pRequest->headerValue(userHeader);

   // remove the header
   pRequest->removeHeader(userHeader);

   // parse optional user identity display out of the header
   std::string userDisplay = userIdentityDisplay(user, defaultUserDisplay);

   // set the user display as a header to forward to rsession
   pRequest->setHeader(kRStudioUserIdentityDisplay, userDisplay);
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

      // validate header rewrite rule if we have one
      std::string rewriteRule = options().getOverlayOption(kAuthProxyUserHeaderRewrite);
      if (!rewriteRule.empty())
      {
         boost::regex re;
         std::string replacement;
         std::string errMsg;
         if (!parseHeaderRewriteRule(rewriteRule, &re, &replacement, &errMsg))
         {
            boost::format fmt("Invalid user rewrite rule \"%1%\". %2%. "
                              "Rewrite rule will not be applied.");
            std::string msg = boost::str(fmt % rewriteRule % errMsg);
            LOG_ERROR_MESSAGE(msg);
         }
      }

      // add proxy request filter to strip authentication header from
      // requests to rsession and add an identity header
      server::session_proxy::setProxyRequestFilter(sessionProxyRequestFilter);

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
