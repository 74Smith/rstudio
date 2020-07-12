/*
 * ServerProxyAuth.cpp
 *
 * Copyright (C) 2009-12 by RStudio, PBC
 *
 */

#include "ServerProxyAuth.hpp"

#include <boost/shared_ptr.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <shared_core/Error.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/CSRFToken.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/URL.hpp>
#include <core/system/Crypto.hpp>
#include <core/DateTime.hpp>
#include <core/RegexUtils.hpp>

#include <core/text/TemplateFilter.hpp>

#include <monitor/MonitorClient.hpp>

#include <session/SessionConstants.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerLicense.hpp>
#include <server/ServerSessionManager.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerValidateUser.hpp>

#include "../ServerLoginPages.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace proxy_auth {

namespace {

const char * kRedirectDelay = "redirectDelay";
const char * kSignInUrl = "signInUrl";
const char * kUsername = "username";
const char * kProxiedSignIn = "/auth-proxied-sign-in";

void removeAuthCookie(const http::Request& request,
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

void redirectToSignIn(const http::Request& request,
                      http::Response* pResponse,
                      ErrorType error = kErrorNone)
{
   // build query string
   core::http::Fields queryParams;
   queryParams.push_back(std::make_pair("appUri", request.uri()));
   if (error != kErrorNone)
     queryParams.push_back(std::make_pair(kErrorParam, safe_convert::numberToString(error)));
   std::string queryString;
   core::http::util::buildQueryString(queryParams, &queryString);

   // redirect
   pResponse->setMovedTemporarily(
                     request,
                     core::http::URL::uncomplete(request.uri(), auth::handler::kSignIn) + "?" + queryString);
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

void setAuthCookie(const core::http::Request& request,
                   const std::string& username,
                   bool persist,
                   core::http::Response* pResponse,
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
      boost::optional<boost::gregorian::days> expiry;
      if (persist)
         expiry = boost::gregorian::days(staySignedInDays);
      else
         expiry = boost::none;

      core::http::secure_cookie::set(kUserIdCookie,
                                     username,
                                     request,
                                     boost::posix_time::time_duration(24*staySignedInDays,
                                                                      0,
                                                                      0,
                                                                      0),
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
                                     boost::posix_time::time_duration(24*staySignedInDays,
                                                                      0,
                                                                      0,
                                                                      0),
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
      if (persist)
         expiry = boost::posix_time::minutes(authTimeoutMinutes);
      else
         expiry = boost::none;

      // set the secure user id cookie
      core::http::secure_cookie::set(kUserIdCookie,
                                     username,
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
                                       persist ? "1" : "0",
                                       server::options().wwwUrlPathPrefix(),
                                       true,
                                       secureCookie);
      persistCookie.setExpires(boost::posix_time::minutes(authTimeoutMinutes));
      pResponse->addCookie(persistCookie);

      core::http::setCSRFTokenCookie(request, expiry, csrfToken, server::options().wwwUrlPathPrefix(), secureCookie, pResponse);
   }
}

std::string getUsernameFromHeader(const core::http::Request& request)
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
   std::string proxyUsername = usernameHeader.substr(0, pos);
   return proxyUsername;
}

std::string getUserIdentifier(const core::http::Request& request,
                              http::Response* pResponse = nullptr)
{
   std::string proxyUsername = getUsernameFromHeader(request);
   if (!pResponse)
   {
      // if we got here, this is a result of the session proxy filter
      // auth was already successful earlier in the pipeline, so just
      // return the proxy username
      return proxyUsername;
   }

   // if no header was present, return the empty username
   if (proxyUsername.empty())
      return std::string();

   // this request was presented with a previously generated auth cookie
   // ensure that the proxy username matches the supplied auth cookie
   // if not, we need to force the user to log back in, because the cookie
   // has expired due to timeout
   std::string cookieUsername = core::http::secure_cookie::readSecureCookie(request, kUserIdCookie);
   if (cookieUsername != proxyUsername)
   {
      removeAuthCookie(request, pResponse);
      return std::string();
   }

   // usernames match - auth granted
   return proxyUsername;
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return userIdentifier;
}

bool isMessageSigned(const http::Request& request)
{
   // get the message signature from the header and fail out if it's not there
   std::string messageSignature = request.headerValue("X-Proxy-Signature");
   if (messageSignature.empty())
      return false;

   // get the date header and ensure that this request is not too old for us to accept
   // dates are to be specified in the official HTTP format (ex: Wed, 21 Oct 2015 07:28:00 GMT)
   std::string date = request.headerValue("Date");
   if (date.empty())
   {
      std::string error = "Proxy request did not specify a date. A valid date must be present on all requests";
      LOG_ERROR(systemError(boost::system::errc::permission_denied, error, ERROR_LOCATION));
      return false;
   }

   // verify the date is in the correct format
   // if not, we will fail out to ensure that an attacker can not supply
   // invalid dates that can exploit the integrity of the system
   if (!http::util::isValidDate(date))
   {
      std::string error = "Proxy request specified an invalid date: " + date +
                          ". Only HTTP Dates are supported (see HTTP spec for more details)";
      LOG_ERROR(systemError(boost::system::errc::permission_denied, error, ERROR_LOCATION));
      return false;
   }

   boost::posix_time::ptime requestTime = http::util::parseHttpDate(date);

   // check to ensure the request date is not more than 60 seconds apart from now
   // 60 seconds provides good security while still allowing for a bit of clock skew
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   boost::posix_time::time_duration timeDelta = now - requestTime;
   if (abs(timeDelta.total_seconds()) > 60)
   {
      std::string error = std::string("Proxy request specified a date that was more than 60 seconds ") +
                          "different from now. Please ensure the proxy clock is synchronized " +
                          "with the local clock.";
      LOG_ERROR(systemError(boost::system::errc::permission_denied, error, ERROR_LOCATION));
      return false;
   }

   // compute hmac for the message
   std::string username = request.headerValue(server::options().getOverlayOption(kAuthProxyUserHeader));
   std::string signedPayload = username +
                               "\n" +
                               date +
                               "\n" +
                               request.body();
   std::vector<unsigned char> hmac;
   Error error = core::system::crypto::HMAC_SHA2(signedPayload, core::http::secure_cookie::getKey(), &hmac);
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
   std::string userIdentifier = getUserIdentifier(request, pResponse);
   if (userIdentifier.empty())
   {
      redirectToSignIn(request, pResponse);
      return false;
   }
   return true;
}

void signInThenContinue(const core::http::Request& request,
                        core::http::Response* pResponse)
{
   // clear cookies - they are invalid if we got here
   removeAuthCookie(request, pResponse);

   redirectToSignIn(request, pResponse);
}

void refreshCredentialsThenContinue(
            boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   signInThenContinue(pConnection->request(), &pConnection->response());
   pConnection->writeResponse();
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

void loadSignInPage(const http::Request& request,
                    http::Response* pResponse,
                    const std::string& proxyUsername)
{
   // get the path to the login file
   Options& options = server::options();
   FilePath wwwPath(options.wwwLocalPath());
   FilePath signInFilePath = wwwPath.completePath(
                                    "templates/proxied-auth-sign-in.htm");

   // setup template variables
   std::map<std::string,std::string> variables;
   fillLoginFields(request, &variables);
   int redirectDelay = server::getServerIntOption(kAuthProxySignInDelay, 0);
   variables[kRedirectDelay] = safe_convert::numberToString(redirectDelay);
   variables[kSignInUrl] = server::getServerStringOption(kAuthProxySignInUrl);

   // parse optional user identity display out of the header
   std::string userHeader = options.getOverlayOption(kAuthProxyUserHeader);
   std::string user = request.headerValue(userHeader);
   std::string userDisplay = userIdentityDisplay(user, proxyUsername);
   variables[kUsername] = userDisplay;

   // return login (processing template)
   pResponse->setNoCacheHeaders();
   text::TemplateFilter templateFilter(variables);
   pResponse->setFile(signInFilePath, request, templateFilter);
   pResponse->setContentType("text/html");
}

void signIn(const http::Request& request, http::Response* pResponse)
{
   // any attempt to load the sign in page with a valid cookie is sent back
   std::string cookieUsername = core::http::secure_cookie::readSecureCookie(request, kUserIdCookie);
   if (!cookieUsername.empty())
   {
      pResponse->setMovedTemporarily(request, "./");
      return;
   }

   std::string proxyUsername = getUsernameFromHeader(request);
   if (proxyUsername.empty())
   {
      redirectToProxy(request, pResponse);
      return;
   }

   loadSignInPage(request, pResponse, proxyUsername);
}

void doSignIn(boost::shared_ptr<core::http::AsyncConnection> pConn)
{
   const http::Request& request = pConn->request();
   http::Response* pResponse = &pConn->response();

   std::string appUri = request.formFieldValue("appUri");
   if (appUri.empty() || appUri[0] != '/')
      appUri = "/" + appUri;

   std::string proxyUsername = getUsernameFromHeader(request);
   if (proxyUsername.empty())
   {
      redirectToProxy(request, pResponse);
      return;
   }

   // verify signature on the message - if it's invalid, redirect to the sign-in page - log a warning in this case
   if (server::getServerBoolOption(kAuthProxyRequireHmac) && !isMessageSigned(request))
   {
      LOG_WARNING_MESSAGE("Request received for user " + proxyUsername +
                           " contained proxy auth header but an invalid signature. Please ensure proxy " +
                           " is correctly signing messages.");
      redirectToSignIn(request, pResponse, kErrorProxiedBadSignature);
      return;
   }

   // ensure it's a valid local user account
   if (!server::auth::validateUser(proxyUsername))
   {
      redirectToSignIn(request, pResponse, kErrorUserUnauthorized);
      return;
   }
   
   // ensure user is not throttled from logging in before generating a new token
   if (auth::handler::isUserSignInThrottled(proxyUsername))
   {
      redirectToSignIn(request, pResponse, kErrorServer);
      return;
   }

   // ensure user is licensed to use the product
   bool isLicensed = false;
   Error error = auth::handler::overlay::isUserLicensed(proxyUsername, &isLicensed);
   if (error)
   {
      LOG_ERROR(error);
      redirectToSignIn(request, pResponse, kErrorUserLicenseSystemUnavailable);
      return;
   }
   if (!isLicensed)
   {
      redirectToSignIn(request, pResponse, kErrorUserLicenseLimitReached);
      return;
   }

   // this request was presented without an auth cookie so we need to
   // generate a new one for the user - this auth cookie will be used
   // to ensure that we can periodically force the user to relogin
   //
   // note: we do not persist the auth cookie for proxy auth because
   // we want to force users to use their company auth if they end their browser session
   setAuthCookie(request, proxyUsername, false, pResponse, true);

   // notify monitor of login
   using namespace monitor;
   client().logEvent(Event(kAuthScope,
                           kAuthLoginEvent,
                           "",
                           proxyUsername));

   pResponse->setMovedTemporarily(request, appUri);
   pConn->writeResponse(pResponse);
}

void signOut(const http::Request& request, http::Response* pResponse)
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
   removeAuthCookie(request, pResponse);

   // invalidate the auth cookie so that it can no longer be used
   auth::handler::invalidateAuthCookie(request.cookieValue(kUserIdCookie));

   // redirect to login page
   redirectToProxy(request, pResponse);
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
      handler.refreshAuthCookies = boost::bind(setAuthCookie, _1, _2, _3, _4, true);
      auth::handler::registerHandler(handler);

      uri_handlers::add(kProxiedSignIn, doSignIn);
   }

   return Success();
}


} // namespace proxy_auth
} // namespace server
} // namespace rstudio
