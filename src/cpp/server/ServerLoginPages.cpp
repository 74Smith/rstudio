/*
 * ServerLoginPages.cpp
 *
 * Copyright (C) 2009-20 by RStudio, PBC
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

#include "ServerLoginPages.hpp"

#include <shared_core/SafeConvert.hpp>
#include <shared_core/FilePath.hpp>

#include <core/http/URL.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/activation/Activation.hpp>
#include <core/text/TemplateFilter.hpp>

#include <monitor/MonitorClient.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerValidateUser.hpp>

const char * const kLicensee = "licensee";
const char * const kLicensePrefix = "licensePrefix";
const char * const kLicensedTo = "Licensed To";

const char * const kStaySignedInDisplay = "staySignedInDisplay";
const char * const kAuthTimeoutMinutes = "authTimeoutMinutes";
const char * const kAuthTimeoutMinutesDisplay = "authTimeoutMinutesDisplay";

namespace rstudio {
namespace server {

std::string loginErrorMessage(ErrorType error)
{
   switch (error)
   {
      case kErrorNone:
         return "";
      case kErrorInvalidLogin: 
         return "Incorrect or invalid username/password";
      case kErrorServer:
         return "Temporary server error, please try again";
      case kErrorUserUnauthorized:
         return "Unauthorized user.";
      case kErrorUserLicenseLimitReached:
         return "The user limit for this license has been reached, or you are not allowed access.";
      case kErrorUserLicenseSystemUnavailable:
         return "The user licensing system is temporarily unavailable. Please try again later.";
      case kErrorGoogleInvalid:
         return "Invalid response returned from Google.";
      case kErrorGoogleCommunication:
         return "Error communicating with Google.";
      case kErrorGoogleStatus:
         return "Unexpected HTTP status returned from Google.";
      case kErrorGoogleAuthResponse:
         return "Unexpected authentication resonse from Google.";
      case kErrorSamlInvalid:
         return "Internal SAML error. Please contact RStudio support.";
      case kErrorSamlBadStatus:
         return "SAML authenticaton failed. Please contact an administrator.";
      case kErrorSamlNoUser:
         return "SAML returned no user identification. Please contact an administrator.";
      case kErrorProxiedBadSignature:
         return "Invalid proxy request";
   }
   return "";
}

void fillLoginFields(const core::http::Request& request,
                     const std::string& formAction,
                     std::map<std::string, std::string>& variables)
{
   variables["action"] = core::http::URL::uncomplete(request.uri(), formAction);

   // fill stay signed in
   variables[kStaySignedInDisplay] = getServerBoolOption(kAuthStaySignedIn) ? "block" : "none";
   int timeoutMinutes = server::options().authTimeoutMinutes();
   variables[kAuthTimeoutMinutesDisplay] = timeoutMinutes > 0 ? "block" : "none";
   variables[kAuthTimeoutMinutes] = core::safe_convert::numberToString(timeoutMinutes);

   // fill error
   std::string error = request.queryParamValue(kErrorParam);
   variables[kErrorMessage] = loginErrorMessage(static_cast<ErrorType>(
            core::safe_convert::stringTo<unsigned>(error, kErrorNone)));
   variables[kErrorDisplay] = error.empty() ? "none" : "block";

   // show licensee information if known
   std::string licensee = core::activation::licensee();
   if (licensee.length() > 0)
   {
      variables[kLicensee] = licensee;
      variables[kLicensePrefix] = kLicensedTo;
   }
   else
   {
      variables[kLicensee] = "";
      variables[kLicensePrefix] = "";
   }

   // get the application uri the user was on the way to (default to
   // root location if it isn't specified)
   variables[kAppUri] = request.queryParamValue(kAppUri);

   // include custom login page html
   variables[kLoginPageHtml] = server::options().authLoginPageHtml();
}

void loadLoginPage(const core::http::Request& request,
                   core::http::Response* pResponse,
                   const std::string& templatePath,
                   const std::string& formAction,
                   std::map<std::string,std::string> variables)
{
   // setup template variables
   fillLoginFields(request, formAction, variables); 

   // get the path to the template file
   Options& options = server::options();
   core::FilePath wwwPath(options.wwwLocalPath());
   core::FilePath signInFilePath = wwwPath.completePath(templatePath);
   core::text::TemplateFilter templateFilter(variables);

   // don't allow sign-in page to be framed by other domains (clickjacking
   // defense)
   pResponse->setFrameOptionHeaders(options.wwwFrameOrigin());

   // return login (processing template)
   pResponse->setNoCacheHeaders();
   pResponse->setFile(signInFilePath, request, templateFilter);
   pResponse->setContentType("text/html");
}

std::string generateLoginPath(const core::http::Request& request,
                              const std::string& appUri,
                              ErrorType error /*= kErrorNone*/)
{
   // build fields
   core::http::Fields fields ;
   fields.push_back(std::make_pair(kAppUri, appUri));
   if (error != kErrorNone)
     fields.push_back(std::make_pair(kErrorParam, core::safe_convert::numberToString(error)));

   // build query string
   std::string queryString ;
   if (!fields.empty())
     core::http::util::buildQueryString(fields, &queryString);

   // generate url
   std::string signInPath = core::http::URL::uncomplete(request.uri(), auth::handler::kSignIn);
   if (!queryString.empty())
     signInPath += ("?" + queryString);
   return signInPath;
}

void redirectToLoginPage(const core::http::Request& request,
                         core::http::Response* pResponse,
                         const std::string& appUri,
                         ErrorType error /*= kErrorNone*/)
{
   pResponse->setMovedTemporarily(
                         request,
                         generateLoginPath(request, appUri, error));
}

std::string generateCallbackUrl(const core::http::Request& request,
                                const std::string& fallbackOverlayOption,
                                const std::string& path /*= ""*/)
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

   std::string overrideBaseUri = options().getOverlayOption(fallbackOverlayOption);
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
   std::string returnToUrl = core::http::URL::complete(baseURL, path);
   return returnToUrl;
}

LoginState parseLoginState(const std::string& state)
{
   std::size_t pos = state.find(':');
   if (pos == std::string::npos)
      return LoginState();

   LoginState loginState;
   loginState.appUri = state.substr(pos + 1);
   // If a partial URL, inject back the removed slash
   bool isCompleteUrl = (loginState.appUri.find("http://") == 0 || loginState.appUri.find("https://") == 0);
   if (!isCompleteUrl)
   {
      loginState.appUri = "/" + loginState.appUri;
   }
   loginState.staySignedIn = state.substr(0, pos) == "1";
   return loginState;
}

LoginState getLoginState(const core::http::Request& request,
   const std::string& originalUri,
   const std::string& sourceUri)
{
   LoginState loginState;
   loginState.appUri = request.formFieldValue(kAppUri);

   // for some reason integration (i.e. google) don't like 
   // the preceding slash, and will infinitely redirect back 
   // to the login page
   boost::trim_left_if(loginState.appUri, boost::is_any_of("/"));

   // fix up the redirect uri to be the original uri 
   // replaced with the redirect uri
   std::string resultUri = originalUri;
   boost::replace_all(resultUri, sourceUri, loginState.appUri);
   core::http::URL uri(resultUri);
   loginState.appUri = uri.path();

   // again, we need to trim off preceding / characters
   boost::trim_left_if(loginState.appUri, boost::is_any_of("/"));

   std::string staySignedIn = request.formFieldValue(kStaySignedIn);
   loginState.staySignedIn = staySignedIn == "1";
   return loginState;
}

std::string loginStateToString(const LoginState& loginState)
{
   return std::string(loginState.staySignedIn ? "1" : "0") + ":" + loginState.appUri;
}

ErrorType setLoginValidationEvent(const std::string& username, bool authenticated /*= true*/) {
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
      using namespace monitor;
      client().logEvent(Event(kAuthScope,
                              kAuthLoginThrottledEvent,
                              "",
                              username));

      return kErrorServer;
   }

   // ensure user is licensed to use the product
   bool isLicensed = false;
   core::Error error = auth::handler::overlay::isUserLicensed(username, &isLicensed);
   if (error)
   {
      using namespace monitor;
      client().logEvent(Event(kAuthScope,
                              kAuthLicenseFailedEvent,
                              "",
                              username));

      LOG_ERROR(error);
      return kErrorUserLicenseSystemUnavailable;
   }

   if (!isLicensed)
   {
      using namespace monitor;
      client().logEvent(Event(kAuthScope,
                              kAuthLoginUnlicensedEvent,
                              "",
                              username));

      return kErrorUserLicenseLimitReached;
   }

   if (!authenticated) {
      // register failed login with monitor
      using namespace monitor;
      client().logEvent(Event(kAuthScope,
                              kAuthLoginFailedEvent,
                              "",
                              username));

      return kErrorInvalidLogin;
   }

   using namespace monitor;
   client().logEvent(Event(kAuthScope,
                           kAuthLoginEvent,
                           "",
                           username));

   return kErrorNone;
}

std::string setLogoutEvent(std::string& userIdentifier)
{
   // register logout with monitor if we have the username
   if (!userIdentifier.empty())
   {
      std::string username = auth::handler::userIdentifierToLocalUsername(userIdentifier);

      using namespace monitor;
      client().logEvent(Event(kAuthScope,
                              kAuthLogoutEvent,
                              "",
                              username));
      return username;
   }
   return "";
}

} // namespace server
} // namespace rstudio
