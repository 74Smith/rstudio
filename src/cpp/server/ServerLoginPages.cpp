/*
 * ServerLoginPages.cpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#include <boost/format.hpp>

#include <shared_core/SafeConvert.hpp>
#include <shared_core/FilePath.hpp>

#include <core/http/URL.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/text/TemplateFilter.hpp>

#include <core/activation/Activation.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include <server/ServerOptions.hpp>
#include <server/auth/ServerAuthHandler.hpp>

const char * const kLicensee = "licensee";
const char * const kLicensePrefix = "licensePrefix";
const char * const kLicensedTo = "Licensed To";

const char * const kStaySignedInDisplay = "staySignedInDisplay";
const char * const kAuthTimeoutMinutes = "authTimeoutMinutes";
const char * const kAuthTimeoutMinutesDisplay = "authTimeoutMinutesDisplay";
const char * const kIsRStudioProDesktop = "isRdp";
const char * const kLogoHtml = "logoHtml";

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
         return "Unexpected authentication response from Google.";
      case kErrorSamlInvalid:
         return "Internal SAML error. Please contact RStudio support.";
      case kErrorSamlBadStatus:
         return "SAML authentication failed. Please contact an administrator.";
      case kErrorSamlNoUser:
         return "SAML returned no user identification. Please contact an administrator.";
      case kErrorOpenIdInvalid:
         return "Internal OpenID error. Please contact RStudio support.";
      case kErrorOpenIdBadStatus:
         return "OpenID authentication failed. Please contact an administrator.";
      case kErrorOpenIdNoUser:
         return "OpenID returned no user identification. Please contact an administrator.";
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
   variables[kStaySignedInDisplay] = auth::handler::overlay::canStaySignedIn() ? "block" : "none";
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
   bool isRdp = request.queryParamValue(kIsRStudioProDesktop) == "1";
   boost::format logoImgHtmlFormat(R"DELIM(<img src="images/rstudio.png" width="78" height="27" alt="%1%"/>)DELIM");
   if (!isRdp)
   {
      variables[kLoginPageHtml] = server::options().authLoginPageHtml();

      // render logo with links
      std::string logoImgHtml = boost::str(logoImgHtmlFormat % "RStudio Logo (goes to external site)");
      variables[kLogoHtml] = R"DELIM(<a href="https://www.rstudio.com/">)DELIM" + logoImgHtml + "</a>";
   }
   else
   {
      variables[kLoginPageHtml] = server::options().authRdpLoginPageHtml();

      // render logo without links - user should not be able
      // to freely navigate in RDP
      std::string logoImgHtml = boost::str(logoImgHtmlFormat % "RStudio Logo");
      variables[kLogoHtml] = logoImgHtml;
   }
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
   // the original request points to a session, be sure to return to it after signin
   std::string path = appUri;
   std::string sessionContextHeader = request.headerValue("X-RStudio-SessionContext");
   if (!sessionContextHeader.empty() && path.find(sessionContextHeader) == std::string::npos)
   {
      path = core::http::URL::complete(sessionContextHeader, "." + path);
   }

   // build fields
   core::http::Fields fields;
   fields.push_back(std::make_pair(kAppUri, path));
   if (error != kErrorNone)
     fields.push_back(std::make_pair(kErrorParam, core::safe_convert::numberToString(error)));

   // build query string
   std::string queryString;
   if (!fields.empty())
     core::http::util::buildQueryString(fields, &queryString);

   // generate url
   std::string signInPath = core::http::URL::uncomplete(request.baseUri(), auth::handler::kSignIn);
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
   // otherwise, we just redirect back to our own base uri
   std::string baseUri;
   std::string overrideBaseUri = options().getOverlayOption(fallbackOverlayOption);
   if (!overrideBaseUri.empty())
   {
      baseUri = overrideBaseUri;
   }
   else
   {
      // base uri is the proxied uri without the path
      // **Always use proxied URI**: This address will be
      // sent as data over to the authentication mechanism
      // and it must never refer to an internal address.
      baseUri = request.proxiedUri();
      if (request.uri() != "/")
      {
         std::string sessionContextHeader = request.headerValue("X-RStudio-SessionContext");
         if (!sessionContextHeader.empty())
         {
            // remove the session context (e.g., /s/<sessionid>) from
            // the URL. Login is always tied to RStudio's root URL
            if (sessionContextHeader[sessionContextHeader.length() -1] == '/')
               sessionContextHeader.pop_back();
            boost::algorithm::replace_all(baseUri, sessionContextHeader, "");
         }
         boost::algorithm::replace_all(baseUri, request.uri(), "");
      }
   }
   // preserve base uri path (i.e. proxy) and join it with 
   // the passed path, retuning the sanitized resulting uri
   std::string uriPath = core::http::URL(baseUri).path() + path;
   std::string uri = core::http::URL::complete(baseUri, uriPath);
   return uri;
}

LoginState parseLoginState(const std::string& state)
{
   std::size_t pos = state.find(':');
   if (pos == std::string::npos)
      return LoginState();

   LoginState loginState;
   loginState.appUri = state.substr(pos + 1);
   loginState.staySignedIn = state.substr(0, pos) == "1";
   return loginState;
}

LoginState getLoginState(const core::http::Request& request, const std::string& sourceUri)
{
   LoginState loginState;
   loginState.appUri = request.formFieldValue(kAppUri);

   // for some reason integration (i.e. google) don't like 
   // the preceding slash, and will infinitely redirect back 
   // to the login page
   boost::trim_left_if(loginState.appUri, boost::is_any_of("/"));

   // fix up the redirect uri to be the original uri 
   // replaced with the redirect uri
   std::string resultUri = request.uri();
   boost::replace_all(resultUri, sourceUri, loginState.appUri);
   loginState.appUri = resultUri;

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

} // namespace server
} // namespace rstudio
