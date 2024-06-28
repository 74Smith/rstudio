/*
 * WorkbenchApi.cpp
 *
 * Copyright (C) 2024 by RStudio, PBC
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

#include "WorkbenchApi.hpp"
#include "VersionEndpoint.hpp"
#include "GetSessionApi.hpp"

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <sstream>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerScheduler.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/session/ServerSessionProxy.hpp>

#include "../workspaces/Workspaces.hpp"
#include <session/SessionWorkspaces.hpp>


using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

Error initialize()
{  
   if (!server::options().serverOffline())
   {  
      uri_handlers::add("/api/version", boost::bind(handleVersionRequest, _1));
      uri_handlers::add("/api/get_session", boost::bind(handleGetSessionRequest, _1));
   }
   return Success();
}

void sendRequestToWorkspaces(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                             const std::string& methodName,
                             const std::string& username,
                             const json::Object& forwardParams,
                             core::http::ResponseHandler responseHandler,
                             core::http::ErrorHandler errorHandler)
{
   core::r_util::SessionContext context(username, session::workspaces::workspacesSessionScope());

   ptrConnection->setUsername(username);

   LOG_DEBUG_MESSAGE("Start proxy to rworkspaces method: " + methodName + ": " + ptrConnection->request().debugInfo());

   server::workspaces::sendMethodToWorkspaces(
                  ptrConnection->ioService(),
                  username,
                  methodName,
                  forwardParams,
                  responseHandler,
                  errorHandler,
                  core::http::ChunkHandler(),
                  server::session_proxy::sessionRetryProfile(ptrConnection, context));
}

bool validateRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                     const std::string& username, Permission permission, bool allowAuthCookie, std::string* pAuthUser)
{
   const core::http::Request& request = ptrConnection->request();
   std::string tokenUser;

   // when these get used in the UI check cookie first for performance
   if (!tokenStore().validateApiRequest(request, username, permission, &tokenUser))
   {
      if (allowAuthCookie)
      {
         std::string cookieUser = auth::handler::getUserIdentifier(request,
                                 true /* enforce userListCookie for licensing like main filter */);
         if (!cookieUser.empty())
         {
            ptrConnection->setUsername(cookieUser);
            LOG_DEBUG_MESSAGE("Valid auth cookie for api request: " + request.debugInfo());
            *pAuthUser = cookieUser;
            return true;
         }
      }
   }
   else
   {
      *pAuthUser = tokenUser; // may be empty if not a user token
      ptrConnection->setUsername(tokenUser); // improves debugInfo
      LOG_DEBUG_MESSAGE("Valid api token for api request: " + request.debugInfo());
      return true;
   }
   LOG_DEBUG_MESSAGE("Returning invalid request");
   return false;
}

} // namespace api
} // namespace server
} // namespace rstudio
