/*
 * ServerSessionRpc.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <server/session/ServerSessionRpc.hpp>

#include <shared_core/json/Json.hpp>

#include <core/SocketRpc.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>
#include <core/system/User.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/SecureKeyFile.hpp>

#include <server/ServerPaths.hpp>
#include <server/session/ServerSessionManager.hpp>
#include <server/session/SessionRefreshTokenManager.hpp>

#define kInvalidSecretEndpoint "/invalid_secret"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace session_rpc {

namespace overlay {

typedef boost::function<void(
   const auth::SecureAsyncUriHandlerFunction&,
   http::AsyncUriHandlerFunction,
   bool,
   boost::shared_ptr<core::http::AsyncConnection>)> ValidationHandler;

Error initialize(
   const boost::shared_ptr<http::AsyncServer>& pSessionRpcServer,
   const std::string& sessionSharedSecret,
   ValidationHandler validationHandler,
   http::AsyncUriHandlerFunction invalidRequestHandler);

void addHandler(
   const std::string& prefix,
   const auth::SecureAsyncUriHandlerFunction& handler,
   bool allowUserAccess);

void addHttpProxyHandler(
   const std::string& prefix,
   const auth::SecureAsyncUriHandlerFunction& handler);

}

namespace {

std::string s_sessionSharedSecret;
boost::shared_ptr<http::AsyncServer> s_pSessionRpcServer;

void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   pProfile->config.environment.push_back(
            std::make_pair(kServerRpcSecretEnvVar, s_sessionSharedSecret));
}

void writeInvalidRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();
   response.setStatusCode(core::http::status::BadRequest);
   response.setStatusMessage("Invalid request.");
   pConnection->writeResponse();
}

bool validateServerRpcCookie(const http::Request& request, const std::string serverCookieValue, std::string* pUser)
{
   // Must have Via header to indicate proxied request
   std::string via = request.headerValue(kViaHeader);
   if (!boost::algorithm::contains(via, kViaHeaderValue))
      return false;

   using namespace http::secure_cookie;

   std::string cookieData;
   boost::posix_time::ptime expires;
   boost::optional<boost::posix_time::ptime> loginExpiry;
   http::secure_cookie::readSecureCookie(serverCookieValue, &cookieData, &expires, &loginExpiry);
   if (cookieData.empty())
   {
      LOG_WARNING_MESSAGE("Invalid server RPC cookie");
      return false;
   }

   if (expires < boost::posix_time::second_clock::universal_time())
   {
      LOG_WARNING_MESSAGE("Expired servecr RPC Cookie received");
      return false;
   }

   // Server-to-Server RPC Format: "<username>:SERVER_NODE_<nodeId> | <expiry> | <HMAC>"
   std::vector<std::string> parts;
   boost::algorithm::split(parts, cookieData, boost::is_any_of(kUserAndServerNodeDelim));

   if (parts.size() != 2)
   {
      LOG_WARNING_MESSAGE("Malformed server RPC cookie format");
      return false;
   }

   std::string username = parts[0];
   std::string serverNodeId = parts[1];

   if (!boost::algorithm::starts_with(serverNodeId, kServerRpcNodePrefix))
   {
      LOG_WARNING_MESSAGE("Malformed server RPC cookie node ID");
      return false;
   }
   std::string nodeId = serverNodeId.substr(strlen(kServerRpcNodePrefix));

   *pUser = username;
   LOG_DEBUG_MESSAGE("Validated server-to-server RPC cookie for user " + username +
                     " from node " + nodeId);
   return true;
}

// used when clients are sending RPC via TCP
// ensures messages are sent from a trusted (logged in) user
bool validateSecureCookie(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                          std::string* pUser,
                          bool fallbackAllowed)
{
   const http::Request& request = pConnection->request();

   // We use a special server-to-server cookie for proxying in load balanced setups
   std::string serverCookieValue = request.cookieValueFromHeader(kServerRpcCookieHeader);
   if (!serverCookieValue.empty())
   {
      return validateServerRpcCookie(request, serverCookieValue, pUser);
   }

   std::string cookieValue = request.cookieValueFromHeader(kRStudioRpcCookieHeader);
   if (cookieValue.empty())
   {
      if (!fallbackAllowed)
         LOG_WARNING_MESSAGE("No auth cookie supplied for server RPC call");
      return false;
   }

   std::string user = core::http::secure_cookie::readSecureCookie(cookieValue);
   if (user.empty())
   {
      if (!fallbackAllowed)
         LOG_WARNING_MESSAGE("Invalid auth cookie supplied for server RPC call");
      return false;
   }

   auto cookieInStore = session::rpc_refresh::sessionRefreshTokenManager().isCookieInStore(cookieValue);
   if ( !cookieInStore ||cookieInStore.value() == false )
   {
      if (!fallbackAllowed)
         LOG_WARNING_MESSAGE("Auth cookie not found in store for server RPC call");
      return false;
   }

   *pUser = user;
   return true;
}

// validation requiring Rpc secrets
void validationHandler(
      const auth::SecureAsyncUriHandlerFunction& handler,
      http::AsyncUriHandlerFunction unauthorizedResponseFunction,
      bool fallbackAllowed, // failure should not be logged
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   std::string username;

   // if there is no secret, check for a message signature instead
   if (!pConnection->request().containsHeader(kServerRpcSecretHeader))
   {
      if (!validateSecureCookie(pConnection, &username, fallbackAllowed))
      {
         // Not necessarily an error - may be another validation check
         unauthorizedResponseFunction(pConnection);
         return;
      }
   }
   else
   {
      // used for traditional unix socket mode
      // validate that the secret matches what we expect
      std::string secret = pConnection->request().headerValue(kServerRpcSecretHeader);
      if (secret != s_sessionSharedSecret)
      {
         if (!fallbackAllowed)
         {
            LOG_WARNING_MESSAGE("Session attempted to invoke server RPC with invalid "
                                "secret " + secret);
         }
         LOG_DEBUG_MESSAGE("invalid shared secret - auth failed for: " + pConnection->request().uri());
         unauthorizedResponseFunction(pConnection);
         return;
      }

      // get user on the other end of the socket (if available)
      int uid = pConnection->request().remoteUid();
      if (uid != -1)
      {
         core::system::User user;
         Error error = system::getUserFromUserId(uid, user);
         if (error)
         {
            LOG_WARNING_MESSAGE("Couldn't determine user for Server RPC request");
            LOG_ERROR(error);
            unauthorizedResponseFunction(pConnection);
            return;
         }

         username = user.getUsername();
      }
   }
   pConnection->setUsername(username);

   LOG_DEBUG_MESSAGE("Handling session rpc: " + pConnection->request().debugInfo());

   // invoke the wrapped async URI handler
   handler(username, pConnection);
}

} // anonymous namespace

void addHandler(const std::string& prefix,
                const auth::SecureAsyncUriHandlerFunction& handler,
                bool allowUserAccess)
{
   if (s_pSessionRpcServer)
   {
      s_pSessionRpcServer->addHandler(
               prefix, boost::bind(validationHandler,
                                   handler,
                                   writeInvalidRequest,
                                   false /*fallbackAllowed*/,
                                   _1));

      overlay::addHandler(prefix, handler, allowUserAccess);
   }
}

void addHttpProxyHandler(const std::string &prefix,
                         const auth::SecureAsyncUriHandlerFunction &handler)
{
   if (s_pSessionRpcServer)
   {
      s_pSessionRpcServer->addHandler(
               prefix, boost::bind(validationHandler,
                                   handler,
                                   writeInvalidRequest,
                                   false /*fallbackAllowed*/,
                                   _1));

      overlay::addHttpProxyHandler(prefix, handler);
   }
}

void addPeriodicCommand(boost::shared_ptr<PeriodicCommand> pCmd)
{
   if (s_pSessionRpcServer)
   {
      s_pSessionRpcServer->addScheduledCommand(pCmd);
   }
}

Error startup()
{
   // start the server (it might not exist if project sharing isn't on)
   if (s_pSessionRpcServer)
      return s_pSessionRpcServer->run();

   return Success();
}

Error initialize()
{
   // create the async server instance
   s_pSessionRpcServer = boost::make_shared<http::LocalStreamAsyncServer>(
            "Session RPCs",
            std::string(),
            core::FileMode::ALL_READ_WRITE);

   // initialize with path to our socket
   Error error = boost::static_pointer_cast<http::LocalStreamAsyncServer>(s_pSessionRpcServer)->init(
            serverRpcSocketPath());
   if (error)
      return error;

   s_pSessionRpcServer->setScheduledCommandInterval(
            boost::posix_time::milliseconds(kSessionRpcCmdPeriodMs));

   // create the shared secret
   error = key_file::readSecureKeyFile("session-rpc-key",
                                       &s_sessionSharedSecret);
   if (error)
      return error;

   // inject the shared secret into the session
   sessionManager().addSessionLaunchProfileFilter(sessionProfileFilter);

   return overlay::initialize(
      s_pSessionRpcServer,
      s_sessionSharedSecret,
      validationHandler,
      writeInvalidRequest);
}

} // namespace session_rpc
} // namespace server
} // namespace rstudio
