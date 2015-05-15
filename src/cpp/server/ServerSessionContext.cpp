/*
 * ServerSessionContext.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <server/ServerSessionContext.hpp>

#include <boost/regex.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/string/replace.hpp>

#include <core/Error.hpp>

#include <core/http/URL.hpp>
#include <core/http/Util.hpp>
#include <core/http/Response.hpp>

#include <server/ServerUriHandlers.hpp>

using namespace rstudio::core;

#define kSessionContextHeader "X-RStudio-SessionContext"

namespace rstudio {
namespace server {


namespace {



struct Context
{
   bool empty() const { return uriPrefix.empty(); }
   r_util::SessionScope scope;
   std::string uriPrefix;
   std::string uriWithoutContext;
};

const boost::regex& contextRegex()
{
   static boost::regex re("/s/(.+?)/~(\\d+)/");
   return re;
}

Context contextForUri(const std::string& uri)
{
    boost::smatch match;
    if (boost::regex_search(uri, match, contextRegex()))
    {
       Context context;
       context.scope.project = match[1];
       context.scope.id = match[2];
       context.uriPrefix = match[0];
       context.uriWithoutContext = boost::algorithm::replace_first_copy(
                                      uri, context.uriPrefix, "/");
       return context;
    }
    else
    {
       return Context();
    }
}


void sessionContextRequestFilter(http::Request* pRequest)
{
   // get the context uri prefix (if any)
   std::string uri = pRequest->uri();
   Context context = contextForUri(uri);
   if (!context.empty())
   {
      // re-write the uri
      pRequest->setUri(context.uriWithoutContext);

      // write the context id as a special header
      pRequest->addHeader(kSessionContextHeader, context.uriPrefix);
   }
}

void rewriteResponseLocationHeader(const std::string& headerName,
                                   const std::string& originalUri,
                                   const Context& context,
                                   http::Response* pResponse)
{
   // get the address
   std::string address = pResponse->headerValue(headerName);

   // relative address, just replace / with uriPrefix
   if (boost::algorithm::starts_with(address, "/"))
   {
      boost::algorithm::replace_first(address,
                                      "/",
                                      context.uriPrefix);
   }

   // full address
   else
   {
      // find the base url from the original request
      std::string::size_type pos = originalUri.find(context.uriPrefix);
      if (pos != std::string::npos) // precaution, should always be true
      {
         // get the original base url
         std::string baseUrl = originalUri.substr(0, pos);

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

void sessionContextResponseFilter(const std::string& originalUri,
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
      Context context = contextForUri(originalUri);
      if (context.empty())
         return;

      // rewrite location if we have it
      if (!location.empty())
      {
         rewriteResponseLocationHeader(kLocation,
                                       originalUri,
                                       context,
                                       pResponse);
      }

      // rewrite refresh if we have it
      if (!refresh.empty())
      {
         rewriteResponseLocationHeader(kRefresh,
                                       originalUri,
                                       context,
                                       pResponse);
      }
   }
}

} // anonymous namespace


bool sessionContextForRequest(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const std::string& username,
      r_util::SessionContext* pSessionContext)
{
   // check for the speical header
   std::string header = ptrConnection->request().headerValue(kSessionContextHeader);
   if (!header.empty())
   {
      Context context = contextForUri(header);
      *pSessionContext = r_util::SessionContext(username, context.scope);
   }
   else
   {
      *pSessionContext = r_util::SessionContext(username);
   }

   return true;
}

void handleContextInitRequest(const json::JsonRpcRequest& request,
                              json::JsonRpcResponse* pResponse)
{
   // read parameters
   std::string hostPageUrl;
   Error error = json::readParams(request.params, &hostPageUrl);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // supress polling for events after this RPC request
   pResponse->setField("ep", "false");

   // no redirect for now
   pResponse->setResult(json::Value());
}

Error initializeSessionContext()
{
   uri_handlers::addRequestFilter(sessionContextRequestFilter);
   uri_handlers::addResponseFilter(sessionContextResponseFilter);

   return Success();
}

} // namespace server
} // namespace rstudio

