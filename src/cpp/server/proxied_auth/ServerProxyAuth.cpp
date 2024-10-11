/*
 * ServerProxyAuth.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include "ServerProxyAuth.hpp"

#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <core/StringUtils.hpp>
#include <core/http/AsyncConnection.hpp>

#include <core/system/Crypto.hpp>

#include <shared_core/Error.hpp>

#include <server_core/http/SecureCookie.hpp> //for getKey

#include <session/SessionConstants.hpp> //for kRStudioSystemUserIdentity

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerAuthCommon.hpp>

#include <server/session/ServerSessionProxy.hpp>

#include <server_core/ServerLicense.hpp>

#include "../ServerLoginPages.hpp"
#include "../user_service/UserService.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace proxy_auth {

namespace {

const char * kRedirectDelay = "redirectDelay";
const char * kSignInUrl = "signInUrl";
const char * kUsername = "username";
const char * kProxiedSignIn = "/auth-proxied-sign-in";

void redirectToProxy(const http::Request& request,
                     http::Response* pResponse)
{
   // proceed if this is not already a redirect
   if (pResponse->headerValue("Location").empty())
   {
      pResponse->setMovedTemporarily(
                        request,
                        server::getServerStringOption(kAuthProxySignInUrl));
   }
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
   catch (std::exception& e)
   {
      *pErrMsg = std::string("Invalid regex in header rewrite rule: ") + e.what();
      return false;
   }
   catch (...)
   {
      *pErrMsg = "Invalid regex in header rewrite rule: (unknown exception)";
      return false;
   }

   *pReplacement = rule.substr(pos + 1);

   return true;
}

namespace {

Error validateUsernameHeaders(const std::vector<std::string>& usernameHeaders,
                              std::string* pUsernameHeader)
{
   if (usernameHeaders.size() == 0)
   {
      const char* fmt = R"EOF(
Rejected request: header defined by the option '%s' does not exist.
Please see the server documentation section on [Proxy Security Considerations] for more details.
)EOF";

      std::string msg = core::string_utils::sprintf(fmt, kAuthProxyUserHeader);
      return Error(
               boost::system::errc::protocol_error,
               core::string_utils::trimWhitespace(msg),
               ERROR_LOCATION);
   }
   else if (usernameHeaders.size() == 1)
   {
      *pUsernameHeader = usernameHeaders[0];
      return Success();
   }
   else
   {
      // if the header is defined multiple times, but those different
      // instances of the header resolve to the same value, allow the request
      std::set<std::string> uniqueHeaders(usernameHeaders.begin(), usernameHeaders.end());
      if (uniqueHeaders.size() == 1)
      {
         *pUsernameHeader = usernameHeaders[0];
         return Success();
      }

      // if we had multiple incompatible headers, error
      const char* fmt = R"EOF(
Rejected request: header defined by the option '%s' has multiple (%i) incompatible definitions.
Please see the server documentation section on [Proxy Security Considerations] for more details."
)EOF";

      std::string msg = core::string_utils::sprintf(fmt, kAuthProxyUserHeader, uniqueHeaders.size());
      return Error(
                  boost::system::errc::protocol_error,
                  core::string_utils::trimWhitespace(msg),
                  ERROR_LOCATION);
   }
}

} // end anonymous namespace

std::string getUsernameFromHeader(const core::http::Request& request)
{
   // get the username value from headers but ensure there's only one occurrence of the header
   // HTTP allows sending the same header twice but the proxy should send it once, so there
   // might be something fishy going on - returns no username and issue a warning in that case
   std::string headerName = server::options().getOverlayOption(kAuthProxyUserHeader);
   std::vector<std::string> usernameHeaders = http::headerValues(request.headers(), headerName);

   std::string usernameHeader;
   Error error = validateUsernameHeaders(usernameHeaders, &usernameHeader);
   if (error)
   {
      LOG_ERROR(error);
      return std::string();
   }

   // apply re-write rule if we have one
   std::string rewriteRule = server::options().getOverlayOption(kAuthProxyUserHeaderRewrite);
   if (!rewriteRule.empty())
   {
      boost::regex re;
      std::string replacement;
      std::string errMsg;
      if (parseHeaderRewriteRule(rewriteRule, &re, &replacement, &errMsg))
         // use format_all to support conditional replacement
         usernameHeader = boost::regex_replace(usernameHeader, re, replacement, boost::match_flag_type::format_all);
   }

   // take content prior to any slash
   std::size_t pos = usernameHeader.find_first_of('/');
   std::string proxyUsername = usernameHeader.substr(0, pos);
   return proxyUsername;
}

std::string getUserIdentifier(const core::http::Request& request)
{
   std::string proxyUsername = getUsernameFromHeader(request);

   // if no header was present, return the empty username
   if (proxyUsername.empty())
   {
      return std::string();
   }

   std::string cookieUsername = auth::common::getUserIdentifier(request);
   if (cookieUsername.empty())
   {
      return std::string();
   }

   // this request was presented with a previously generated auth cookie
   // ensure that the proxy username matches the supplied auth cookie
   // if not, we need to force the user to log back in, because the cookie
   // has expired due to timeout
   if (cookieUsername != proxyUsername)
   {
      return std::string();
   }

   // usernames match - auth granted
   return proxyUsername;
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return auth::common::userIdentifierToLocalUsername(userIdentifier);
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

void signIn(const http::Request& request, http::Response* pResponse)
{
   std::string proxyUsername = getUsernameFromHeader(request);
   if (proxyUsername.empty())
   {
      redirectToProxy(request, pResponse);
      return;
   }

   // setup template variables
   std::map<std::string,std::string> variables;
   int redirectDelay = server::getServerIntOption(kAuthProxySignInDelay, 0);
   variables[kRedirectDelay] = safe_convert::numberToString(redirectDelay);
   variables[kSignInUrl] = server::getServerStringOption(kAuthProxySignInUrl);

   // parse optional user identity display out of the header
   Options& options = server::options();
   std::string userHeader = options.getOverlayOption(kAuthProxyUserHeader);
   std::string user = request.headerValue(userHeader);
   std::string userDisplay = userIdentityDisplay(user, proxyUsername);
   variables[kUsername] = userDisplay;

   // The sign-in page do a POST to ensure the resulting "Referer"
   // header will contain any prefixes that exist for /auth-sign-in
   // otherwise, the URL could be missing the /s/<sessionid> path
   // An error will be displayed if present in the request
   std::string templatePath = "templates/proxied-auth-sign-in.htm";
   auth::common::signIn(request, pResponse, templatePath, kProxiedSignIn, variables);
}

void doSignIn(boost::shared_ptr<core::http::AsyncConnection> pConn)
{
   const http::Request& request = pConn->request();
   http::Response* pResponse = &pConn->response();

   std::string appUri = request.formFieldValue(kAppUri);
   if (!auth::common::validateSignIn(request, pResponse))
   {
      redirectToLoginPage(request, pResponse, appUri, kErrorServer);
      return;
   }

   std::string proxyUsername = getUsernameFromHeader(request);
   if (proxyUsername.empty())
   {
      redirectToProxy(request, pResponse);
      return;
   }

   if (getServerBoolOption(kUserProvisioningRegisterOnFirstLogin))
   {
      const auto userResult =
          user_service::userServiceClient().ensureUser(proxyUsername);
      if (!userResult)
      {
         LOG_ERROR(userResult.error());
         redirectToLoginPage(request, pResponse, appUri, kErrorServer);
         return;
      }
      const auto scimUser = userResult.value();
      proxyUsername = scimUser.posixName;
   }
   else
   {
      // transform to local username
      proxyUsername =
          auth::handler::userIdentifierToLocalUsername(proxyUsername);
   }
   // this request was presented without an auth cookie so we need to
   // generate a new one for the user - this auth cookie will be used
   // to ensure that we can periodically force the user to relogin
   //
   // note: we do not persist the auth cookie for proxy auth because
   // we want to force users to use their company auth if they end their browser session
   auth::common::doSignIn(request, pResponse, proxyUsername, appUri, false);
   pConn->writeResponse(pResponse);
}

void sessionProxyRequestFilter(core::http::Request* pRequest)
{
   // get the default user identifier
   std::string defaultUserDisplay = getUserIdentifier(*pRequest);

   // set the actual unix user identifier as a header to forward to rsession
   pRequest->setHeader(kRStudioSystemUserIdentity, defaultUserDisplay);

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
      if (!server_core::license::isProfessionalEdition())
      {
         LOG_WARNING_MESSAGE(
           "SSO authentication using the " + std::string(kAuthProxy) +
           " option has been specified however this version of RStudio"
           " server does not support SSO authentication. Falling back to"
           " standard authentication.");
         return Success();
      }

      if (server::getServerBoolOption(kAuthProxyRequireHmac))
      {
         return Error("Unsupported option", 1, "The option " kAuthProxyRequireHmac " is no longer supported. The RStudio Server documentation section for [Proxy Security Considerations] offers other recommendations to be used instead.", ERROR_LOCATION);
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
      std::string signOutUrl = server::getServerStringOption(kAuthProxySignOutUrl);
      if (signOutUrl.empty())
         signOutUrl = server::getServerStringOption(kAuthProxySignInUrl);

      server::auth::handler::Handler handler;
      auth::common::prepareHandler(handler,
                                   signIn,
                                   signOutUrl,
                                   userIdentifierToLocalUsername,
                                   getUserIdentifier);
      auth::handler::registerHandler(handler);

      uri_handlers::add(kProxiedSignIn, doSignIn);
   }

   return Success();
}


} // namespace proxy_auth
} // namespace server
} // namespace rstudio
