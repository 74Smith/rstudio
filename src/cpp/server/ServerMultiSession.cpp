/*
 * ServerMultiSession.cpp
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

#include "ServerMultiSession.hpp"

#include <boost/regex.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/string/replace.hpp>

#include <core/Error.hpp>

#include <core/http/URL.hpp>
#include <core/http/Util.hpp>
#include <core/http/Response.hpp>

#include <session/SessionConstants.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerSessionManager.hpp>


// TODO: unqualfied URL needs to hunt for active/last session

// TODO: what happens for an invalid path -- need to update the URL
// if the session ends up not being able to load

// TODO: when we build our logic for producing routing URLs we need to
// escape when we see "~-\d+" (otherwise ~-digit(s) can't be in any
// of our project paths because it's the terminator)

// TODO: Pro sessions page needs to pickup all sessions and also
// form a stream name which includes project and scope id

// TODO: Our current schme limits project filesystem addresses to ~200
// characters (due to including the project in the stream name and
// due to including the project in the session lock/route file names).
// consider whether this is okay and/or if some type of side file
// should be used to enable longer names.

// -- one solution would be to actually use the full hierarchy in the
// name of the stream path or the sessions entry. enumeration would
// be done via file scanner. no "encoding" at the FS level would be
// necessary.

// TODO: what happens on too long project name? (same as above?)


// TODO: Don't clean up pam sessions by default. Add an option to
// re-enable (e.g. auth-pam-sessions-cleanup=1). Always cleanup
// PAM sessions on a force-suspend? (or create another signal?)

// TODO: Utility to cleanup all pam sessions on a cluster


using namespace rstudio::core;

#define kSessionContextHeader "X-RStudio-SessionContext"

namespace rstudio {
namespace server {
namespace multi_session {

namespace {


struct Context
{
   r_util::SessionScope scope;
   std::string uriPrefix;
   std::string uriWithoutContext;
};


Context contextForUri(const std::string& uri)
{
   Context context;
   r_util::parseSessionUrl(uri,
                           &(context.scope),
                           &(context.uriPrefix),
                           &(context.uriWithoutContext));
   return context;
}


void redirectToLastProjectOpened(const http::Request& request,
                                 http::RequestFilterContinuation continuation)
{
   using namespace boost;
   shared_ptr<http::Response> pResponse = make_shared<http::Response>();
   pResponse->setMovedTemporarily(request, "/s/default/~0/");
   continuation(pResponse);
}


void sessionContextRequestFilter(
            http::Request* pRequest,
            http::RequestFilterContinuation continuation)
{
   // the root url (or index.htm) isn't valid in multi-session mode
   std::string uri = pRequest->uri();
   if (uri == "/" || uri == "/index.htm")
   {
      redirectToLastProjectOpened(*pRequest, continuation);
   }
   else
   {
      // get the context uri prefix (if any)
      std::string uri = pRequest->uri();
      Context context = contextForUri(uri);
      if (!context.uriPrefix.empty())
      {
         // re-write the uri
         pRequest->setUri(context.uriWithoutContext);

         // write the context id as a special header
         pRequest->addHeader(kSessionContextHeader, context.uriPrefix);
      }

      // call the continuation
      continuation(boost::shared_ptr<http::Response>());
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
      if (context.uriPrefix.empty())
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
      return true;
   }
   else
   {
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
   if (getServerBoolOption(kServerMultiSession))
   {
      // set session context source
      session_proxy::setSessionContextSource(sessionContextForRequest);

      // add request and response filters (for uri -> header mapping)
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

