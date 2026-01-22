/*
 * ServerMultiSession.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "ServerMultiSession.hpp"

#include <boost/regex.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/string/replace.hpp>

#include <shared_core/Error.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/URL.hpp>
#include <core/http/Util.hpp>
#include <core/http/Response.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionWorkspaces.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/jupyter/Jupyter.hpp>
#include <server/session/ServerSessionManager.hpp>
#include <server/session/ServerSessionProxy.hpp>

#include "load_balancer/LoadBalancer.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace multi_session {

namespace {


struct Context
{
   r_util::SessionScope scope;
   std::string uriPrefix;
   std::string uriWithoutContext;
   std::string uriBase;
};

Context contextForUri(const std::string& uri)
{
   Context context;
   std::string queryParams;
   r_util::parseSessionUrl(uri,
                           &(context.scope),
                           &(context.uriPrefix),
                           &(context.uriWithoutContext),
                           &(context.uriBase),
                           &queryParams);
   if (!queryParams.empty())
      context.uriWithoutContext = context.uriWithoutContext + queryParams;
   return context;
}

std::string baseAddressFromReferer(const std::string& referer)
{
   std::string sessionScope;
   r_util::parseSessionUrl(referer,
                           nullptr,
                           &sessionScope,
                           nullptr);

   if (!sessionScope.empty())
   {
      // return the first part of the referer value up to the session id URL piece
      std::string baseUrlStr = "/";
      size_t pos = referer.find(sessionScope);
      if (pos != std::string::npos)
         baseUrlStr = referer.substr(0, pos);
      http::URL baseUrl(baseUrlStr);

      // return the path of the base URL (not including host and port information)
      return baseUrl.path();
   }
   else
   {
       size_t index = referer.find("auth-sign-in");
       if (index != std::string::npos)
       {
          // if we got here due to a sign-in redirect, get the base address
          // as the first piece of the uri before the auth sign in
          http::URL baseUrl(referer.substr(0, index - 1));
          return baseUrl.path();
       }
   }

   return std::string();
}

void lastProjectResponseHandler(const core::http::Request& request,
                                const core::http::Response& response,
                                http::RequestFilterContinuation continuation)
{
   using namespace boost;
   shared_ptr<http::Response> pResponse = make_shared<http::Response>();

   if (response.statusCode() == http::status::Ok)
   {
      using namespace rstudio::core::r_util;
      std::string urlPath = boost::algorithm::trim_copy(response.body());

      LOG_DEBUG_MESSAGE("--- Redirecting to last project opened: " + urlPath);

      pResponse->setMovedTemporarily(request, urlPath);
      continuation(pResponse);
   }
   else
   {
      pResponse->assign(response);
      continuation(pResponse);
   }
}

void lastProjectErrorHandler(const Error& error,
                             http::RequestFilterContinuation continuation)
{
   using namespace boost;
   shared_ptr<http::Response> pResponse = make_shared<http::Response>();
   pResponse->setError(error);

   LOG_DEBUG_MESSAGE("--- Error response from last project opened: " + error.getSummary());

   continuation(pResponse);
}


void redirectToHomePage(const http::Request& request,
                        const boost::shared_ptr<http::Response>& response,
                        http::RequestFilterContinuation continuation)
{
   // redirect to the home page located at the workspaces root url
   r_util::SessionScope scope = session::workspaces::workspacesSessionScope();
   std::string urlPath = r_util::urlPathForSessionScope(scope);
   urlPath += (kWorkspaces);

   LOG_DEBUG_MESSAGE("Redirecting to home page: " + urlPath);

   response->setMovedPermanently(request, urlPath);
   continuation(response);
}

void forwardProxyHeaders(const http::Request& fromRequest, http::Request& toRequest)
{
   static const std::string headerNames[] = { "Host", "X-Forwarded-Proto", "X-Forwarded-Host", "X-Forwarded-Port", "Forwarded", "X-RStudio-Request"};

   for (const std::string& headerName : headerNames)
   {
      const std::string& headerVal = fromRequest.headerValue(headerName);
      if (!headerVal.empty())
         toRequest.setHeader(headerName, headerVal);
   }
}

void redirectToLastProjectOpened(boost::asio::io_context& ioContext,
                                 const http::Request& request,
                                 http::RequestFilterContinuation continuation)
{
   // we need to call the rworkspaces executable to sort this out
   // (since it will be able to read from the user's shared storage).
   // however, we don't know exactly where in the cluster the rworkspaces
   // executable is (or even if it's in the cluster) so we need to
   // go in through the front http door and allow the system to route to
   // (and if necessary create) the rworkspaces process

   // create async client for the main server url
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ioContext, serverLocalSocketPath()));

   // build URI
   r_util::SessionScope scope = session::workspaces::workspacesSessionScope();
   std::string uri = r_util::urlPathForSessionScope(scope);
   uri += (kWorkspaces kWorkspacesDefaultSessionScope);

   // add last project and id to uri
   http::Fields params;
   std::string project = request.queryParamValue("project");
   if (!project.empty())
      params.push_back(std::make_pair("project", project));
   std::string id = request.queryParamValue("id");
   if (!id.empty())
      params.push_back(std::make_pair("id", id));
   if (!params.empty())
   {
      std::string queryString;
      http::util::buildQueryString(params, &queryString);
      uri += "?" + queryString;
   }

   // build request
   http::Request projRequest;
   projRequest.setMethod("GET");
   projRequest.setUri(uri);
   bool sslEnabled = getServerBoolOption(kSslEnabled);
   std::string wwwPort = options().wwwPort(sslEnabled);

   // As this is a loopback request to locahost, it needs to set the Host, and X-Forwarded-* headers like a regular proxy server.
   forwardProxyHeaders(request, projRequest);

   projRequest.setHeader("Accept", "*/*");
   projRequest.setHeader("Connection", "close");
   projRequest.setHeader("Cookie", request.headerValue("cookie"));
   std::string userHeader = getServerStringOption(kAuthProxyUserHeader);
   std::string proxiedUser = request.headerValue(userHeader);
   if (!proxiedUser.empty())
      projRequest.setHeader(userHeader, proxiedUser);

   LOG_DEBUG_MESSAGE("- Request to workspaces for last project opened: " + uri + (proxiedUser.empty() ? "" : " proxied user: " + proxiedUser));

   // execute
   pClient->request().assign(projRequest);
   pClient->execute(
       boost::bind(lastProjectResponseHandler, boost::ref(request), _1, continuation),
       boost::bind(lastProjectErrorHandler, _1, continuation));
}


void sessionContextRequestFilter(
            boost::asio::io_context& ioContext,
            http::Request* pRequest,
            http::RequestFilterContinuation continuation)
{
   // the root path (or index.htm) isn't valid in multi-session mode
   std::string path = pRequest->path();

   if (path == "/" || path == "/index.htm")
   {
      // first go through the auth filter so that we ensure that we
      // have the cookies required to send a request to rworkspaces
      boost::shared_ptr<http::Response> pResponse =
                                 boost::make_shared<http::Response>();
      if (!server::auth::handler::mainPageFilter(*pRequest, pResponse.get()))
      {
         continuation(pResponse);
      }
      else
      {
         // This makes the /workspaces/default_session_scope request to rworkspaces to see if we should go
         // go right into the session but this logic seems limited to legacy sessions
         if (options().sessionUseFileStorage())
            redirectToLastProjectOpened(ioContext, *pRequest, continuation);
         else
         {
            boost::shared_ptr<http::Response> pResponse =
                                       boost::make_shared<http::Response>();
            redirectToHomePage(*pRequest, pResponse, continuation);
         }
      }
   }
   else if (path == kServerHomepagePath || path == kServerHomepagePath "/")
   {
      boost::shared_ptr<http::Response> pResponse =
                                 boost::make_shared<http::Response>();
      redirectToHomePage(*pRequest, pResponse, continuation);
   }
   else if (boost::algorithm::contains(path, kLoadBalancerPath))
   {
      boost::shared_ptr<http::Response> pResponse =
         boost::make_shared<http::Response>();
      if (!load_balancer::verifyRequest(pRequest, pResponse))
      {
         continuation(pResponse);
      }
      else
      {
         // call the continuation
         continuation(boost::shared_ptr<http::Response>());
      }
   }
   else
   {
      // get the context uri prefix (if any)
      std::string uri = pRequest->uri();
      Context context = contextForUri(uri);
      if (!context.uriPrefix.empty())
      {
         // re-write the uri
         if (context.scope.isJupyter() ||
             context.scope.isVSCode() || 
             context.scope.isPositron())
         {
            std::string baseAddress = "";
            std::string rootPath = pRequest->rootPath();
            if (rootPath == kRequestDefaultRootPath)
            {
               // if we have a referer, we want to determine its base address
               // when rewriting URLs we need to ensure they are redirected back to
               // the refering original base and not the base of rserver-http
               std::string referer = pRequest->headerValue("referer");
               if (!referer.empty())
                  baseAddress = baseAddressFromReferer(referer);

               // HACK fix up - for some reason, Jupyter lab will incorrectly construct some
               // lab urls with the wrong referrer - if this is the case, we need to clear /lab portion of the referrer
               if (context.scope.isJupyterLab())
                  boost::replace_last(baseAddress, "/lab", "");

               if (baseAddress.empty())
               {
                  // check to see if the base address is specified on a cookie
                  // in some cases (like websocket requests), the referer is not specified
                  // but we should still have our base address cookie
                  baseAddress = pRequest->cookieValue(kBaseAddressCookie);
               }
            }
            else
            {
               // the base address is the root path as defined in the request
               baseAddress = rootPath;

               // Adjust the uri to not contain the root path, otherwise 
               // it may ended up in two parts of the final uri
               if (boost::algorithm::starts_with(context.uriWithoutContext, rootPath))
               {
                  boost::algorithm::replace_first(context.uriWithoutContext, rootPath, "");
               }
            }

            std::string trimmedPrefix = boost::trim_right_copy_if(context.uriPrefix, boost::is_any_of("/"));

            if (context.scope.isJupyter())
            {
               std::string uri = context.uriWithoutContext;

               // if this is a JupyterLab 3.x base URL, we need to go to /lab in order to end up at the right page
               if (context.scope.isJupyterLab() &&
                   (uri.empty() || uri == "/") &&
                   jupyter::labVersion() >= jupyter::JupyterVersion(3, 0, 0))
                  uri = "/lab";

               pRequest->setUri("/jupyter" + baseAddress + trimmedPrefix + uri);
            }
            else if (context.scope.isVSCode())
               pRequest->setUri("/vscode" + context.uriWithoutContext);
            else if (context.scope.isPositron())
               pRequest->setUri("/positron" + context.uriWithoutContext);

            // save the base address on the request - we will use this URI
            // later when proxying requests
            // to ensure that redirects to the home page are handled correctly
            pRequest->addHeader(kSessionBaseUrlHeader, baseAddress);

            // save the original URI for later - if the user is not signed in,
            // we will need to redirect back to this URI after sign in
            pRequest->addHeader(kSessionOriginalUri, uri);

            // parse the sessionId and secure port from the original URI and save it
            // this prefix is stripped during proxying but is needed by WSGI servers
            // (such as Flask) when generating self-referential links in responses
            boost::smatch match;
            boost::regex re("(/s/[0-9a-z]+/p/[0-9a-z]{8}/)");
            if ((context.scope.isVSCode() || context.scope.isPositron()) && regex_utils::search(uri, match, re))
               pRequest->addHeader(kForwardedPrefixHeader, baseAddress + match.str(1));
         }
         else
         {
            pRequest->setUri(context.uriWithoutContext);
         }

         // write the context id as a virtual path
         pRequest->setVirtualPath(context.uriPrefix);
      }

      // call the continuation
      continuation(boost::shared_ptr<http::Response>());
   }
}

void rewriteResponseLocationHeader(const std::string& headerName,
                                   const Context& context,
                                   const http::Request& originalRequest,
                                   http::Response* pResponse)
{
   // get the address
   std::string address = pResponse->headerValue(headerName);

   //
   // NOTE: this is probably the right way to avoid interfering
   // with redirects when they are targeting another session (as
   // the workspaces home page does). however, we are adding this
   // *very* late in the v0.99-700 release cycle so we are going
   // to make a very targeted fix based on inclusion of a header
   //
   /*
   // if it has a session scope then bail if it's not the same
   // one as our context (this is an attempt to redirect to
   // a different session entirely)
   r_util::SessionScope scope;
   r_util::parseSessionUrl(address, &scope, NULL, NULL);
   if (!scope.empty() && (scope != context.scope))
      return;
   */

   //
   // NOTE: slightly more hacky fix for end of v0.99-700 cycle
   //
   // bail if the NoTransformRedirect header is present
   if (!pResponse->headerValue(kRStudioNoTransformRedirect).empty())
      return;

   std::string rootPath = originalRequest.rootPath();

   // relative address, just replace / with uriPrefix
   if (boost::algorithm::starts_with(address, "/"))
   {
      boost::algorithm::replace_first(address,
                                      "/",
                                      context.uriPrefix);
      if (rootPath != kRequestDefaultRootPath)
      {
         // a relative path must always start with the root path if defined
         address = rootPath + address;
      } 
   }
   // full address
   else
   {
      std::string baseUri = originalRequest.baseUri();
      // find the base url from the original request
      std::string::size_type pos = baseUri.find(context.uriPrefix);
      if (pos != std::string::npos) // precaution, should always be true
      {
         // get the original base url
         std::string baseUrl = baseUri.substr(0, pos);

         // if this address starts with the baseUrl and does NOT start
         // with the session context url then substitute
         std::string urlWithContext = baseUrl + context.uriPrefix;
         if (boost::algorithm::starts_with(address, baseUrl) &&
             !boost::algorithm::starts_with(address, urlWithContext))
         {
            boost::algorithm::replace_first(address,
                                            baseUrl + "/",
                                            urlWithContext);
         }
      }
   }

   // replace the header (no-op if both of the above tests fail)
   pResponse->replaceHeader(headerName, address);
}

void sessionContextResponseFilter(const http::Request& originalRequest,
                                  http::Response* pResponse)
{
   // re-write location or refresh header if necessary
   std::string kLocation = "Location";
   std::string kRefresh = "Refresh";
   std::string location = pResponse->headerValue(kLocation);
   std::string refresh = pResponse->headerValue(kRefresh);
   if (!location.empty() || !refresh.empty())
   {
      // find the session context from the original uri
      // (bail if there is none)
      Context context = contextForUri(originalRequest.baseUri());
      if (context.uriPrefix.empty())
         return;

      // rewrite location if we have it
      if (!location.empty())
      {
         rewriteResponseLocationHeader(kLocation,
                                       context,
                                       originalRequest,
                                       pResponse);
      }

      // rewrite refresh if we have it
      if (!refresh.empty())
      {
         rewriteResponseLocationHeader(kRefresh,
                                       context,
                                       originalRequest,
                                       pResponse);
      }
   }
}

bool sessionContextForRequest(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const std::string& username,
      r_util::SessionContext* pSessionContext)
{
   // check for the virtual path
   std::string virtualPath = ptrConnection->request().virtualPath();
   if (!virtualPath.empty())
   {
      Context context = contextForUri(virtualPath);
      *pSessionContext = r_util::SessionContext(username, context.scope);
      return true;
   }
   else
   {
      LOG_DEBUG_MESSAGE("No session context for request: " + ptrConnection->request().uri());

      ptrConnection->response().setError(
               http::status::NotFound,
               "Not found: " + ptrConnection->request().uri());
      ptrConnection->writeResponse();
      return false;
   }
}

void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   pProfile->config.environment.push_back(
                        std::make_pair(kRStudioMultiSession, "1"));

}


} // anonymous namespace


Error initialize()
{
   // multi session disabled when server is in offline mode
   if (!server::options().serverOffline() && getServerBoolOption(kServerMultiSession))
   {
      // set session context source
      session_proxy::setSessionContextSource(sessionContextForRequest);

      // add request and response filters (for uri -> header mapping)
      // note that the request filter defined here will replace the
      // existing one (for root path). This is fine because in Pro
      // that filter would be a no-op - the root path comes as a header
      uri_handlers::setRequestFilter(sessionContextRequestFilter);
      uri_handlers::setResponseFilter(sessionContextResponseFilter);

      // add launch profile filter to indicate multi-session is enabled
      sessionManager().addSessionLaunchProfileFilter(sessionProfileFilter);
   }

   return Success();
}

} // namespace multi_session
} // namespace server
} // namespace rstudio

