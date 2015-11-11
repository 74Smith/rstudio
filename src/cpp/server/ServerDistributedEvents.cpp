/*
 * ServerSessionEvents.hpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <server/ServerUriHandlers.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>

#include <server/ServerSessionManager.hpp>

#include <core/r_util/RSessionContext.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>

#include <session/SessionLocalStreams.hpp>
#include <session/SessionDistributedEvents.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace distributed_events {

namespace {

void handleResponse(const http::Response& response)
{
   // TODO
}

void handleError(const Error& error)
{
   // TODO
}

void proxySessionEventRequest(
      const std::string& username,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // TODO: loop over sessions and proxy request to each of them
   while (false)
   {
      r_util::SessionContext context;

      // create async client
      std::string streamFile = r_util::sessionContextFile(context);
      FilePath streamPath = session::local_streams::streamPath(streamFile);
      boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
       new http::LocalStreamAsyncClient(ptrConnection->ioService(), streamPath));

      // assign request
      pClient->request().assign(ptrConnection->request());

      // call request filter if we have one
      pClient->execute(handleResponse, handleError);
   }
}

} // anonymous namespace


Error initialize()
{
   // expose endpoint for other servers to call
   uri_handlers::add(
      kDistributedEventsEndpoint,
      auth::secureAsyncHttpHandler(proxySessionEventRequest));

   return Success();
}

} // namespace distributed_events
} // namespace server
} // namespace rstudio
