/*
 * ServerSessionProxyOverlay.cpp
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

#include <queue>

#include <boost/algorithm/hex.hpp>
#include <boost/algorithm/string.hpp>

#include <core/system/Crypto.hpp>
#include <core/system/PosixGroup.hpp>
#include <core/system/User.hpp>
#include <core/ExponentialBackoff.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/ChunkProxy.hpp>
#include <core/http/CSRFToken.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/SocketProxy.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/URL.hpp>
#include <core/http/Util.hpp>
#include <core/collection/LruCache.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/Thread.hpp>
#include <core/text/TemplateFilter.hpp>

#include <server_core/UrlPorts.hpp>
#include <server_core/http/LocalhostAsyncClient.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <server_core/launcher/LauncherConstants.hpp>

#include <server/code_server/CodeServer.hpp>
#include <server/ServerConstants.hpp>
#include <server/ServerErrorCategory.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerObject.hpp>
#include <server/DBSessionStoragePolicy.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>
#include <server/vscode/VSCode.hpp>
#include <server/positron/Positron.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionWorkspaces.hpp>

#include "../ServerJobLauncher.hpp"
#include "../ServerJobLauncherRpc.hpp"
#include "../ServerMultiSession.hpp"
#include "../JobLauncherVerification.hpp"

#include "../job_launcher/LauncherClient.hpp"

#include "../workbench-api/WorkbenchApi.hpp"

#define kMinutesPerDay 1440

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace session_proxy {
namespace overlay {

namespace {

class ConnectionStatus
{
public:
   ConnectionStatus(const std::string& message)
   {
      setMessage(message);
   }

   void setMessage(const std::string& message)
   {
      LOCK_MUTEX(mutex_)
      {
         message_ = message;
         msgId_ = core::system::generateShortenedUuid();
      }
      END_LOCK_MUTEX
   }

   std::pair<std::string, std::string> message()
   {
      LOCK_MUTEX(mutex_)
      {
         return std::make_pair(msgId_, message_);
      }
      END_LOCK_MUTEX

      return std::pair<std::string, std::string>();
   }

private:
   boost::mutex mutex_;
   std::string message_;
   std::string msgId_;
};

class AsyncConnectionContext
{
public:
   AsyncConnectionContext(int requestType,
                          const boost::shared_ptr<http::Request>& pRequest,
                          const r_util::SessionContext& context,
                          const boost::shared_ptr<http::AsyncConnection>& pConnection,
                          const ClientHandler& clientHandler = ClientHandler()) :
      requestType_(requestType),
      pRequest_(pRequest),
      context_(context),
      pConnection_(pConnection),
      clientHandler_(clientHandler)
   {
      project_ = http::util::urlEncode(context.scope.projectId().asString());
      sessionIdentifier_ = project_ + context.scope.id();

      if (requestType == RequestType::ClientInit)
      {
         // read client init unique id param
         json::JsonRpcRequest request;
         Error error = json::parseJsonRpcRequest(pRequest->body(), &request);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }

         std::string dummyParam;
         error = json::readParams(request.params, &dummyParam, &clientInitId_);
         if (error)
            LOG_ERROR(error);
      }
   }

   int requestType() { return requestType_; }
   const std::string& project() { return project_; }
   const std::string& sessionIdentifier() { return sessionIdentifier_; }
   const std::string& clientInitId() { return clientInitId_; }
   const std::string& sessionSslCert() { return sessionSslCert_; }

   void setSessionSslCert(std::string cert) { sessionSslCert_ = std::move(cert); }

   const r_util::SessionContext& context() { return context_; }
   boost::shared_ptr<http::Request> request() { return pRequest_; }
   boost::shared_ptr<http::AsyncConnection> connection() { return pConnection_; }
   const ClientHandler& clientHandler() { return clientHandler_; }

   void invokeClientHandler(const boost::shared_ptr<http::IAsyncClient>& pClient)
   {
      if (clientHandler_)
      {
         boost::asio::post(pConnection_->ioContext(), boost::bind(clientHandler_, pClient));
         clientHandler_ = ClientHandler();
      }
   }

private:
   int requestType_;
   boost::shared_ptr<http::Request> pRequest_;
   r_util::SessionContext context_;
   boost::shared_ptr<http::AsyncConnection> pConnection_;
   ClientHandler clientHandler_;

   std::string project_;
   std::string sessionIdentifier_;
   std::string clientInitId_;
   std::string sessionSslCert_;
};

const static std::string kQuitSessionEndpoint = std::string("/rpc/") + kQuitSession;
const static std::string kGetJobConnectionStatus = "get_job_connection_status";

// The port must be in the first capturing group and the regex must include 'https' if using SSL or
// if it's not possible to get https in the same output line, override the protocol based on the
// rserver session-ssl-enabled configuration

// This regex is designed to match a Jupyter Lab or Jupyter Notebook URL without matching any other URLs in the output
// even if they contain ports. Breakdown (without double escapes):
// \:([\d]+) => Starting with ':', capture all the integer characters (the port of the URL) => CAPTURE INDEX 1
// (?:\/[\S]+)*? => lazily match groups of '/' followed by non-whitespace characters to allow for alternate www-root-path
// \/s\/[a-fA-F0-9]\/ => match the /s/<session-id>/ portion of the URL to guarantee it's the Jupyter URL.
// (?:lab|tree)? => match 'lab' at the end of the URL for Jupyter Lab sessions or 'tree' for Jupyter Notebook 7+ sessions or nothing for Jupyter Notebook 6- sessions
// (?:\?token=([\w]+))? => match the token part of the URL and capture the token value, if it exists (token=<token-value>)
// [nested caputre group] ([\w]+) => capture just the value of the token => CAPTURE INDEX 2
// \n => ensure we get a newline after, so we know we're at the end of the URL
const char* s_jupyterUrlRegex = "\\:([\\d]+)(?:\\/[\\S]+)*?\\/s\\/[a-fA-F0-9]{21}\\/(?:lab|tree)?(?:\\?token=([\\w]+))?\n";
const char* s_positronUrlRegex = "Web UI available at https?:\\/\\/[\\S]+:([\\d]+)\\/?(?:\\?tkn=([\\w-]+))?\n";

const char* s_vscodePortRegex = "(?:[Ss]erver listening on|Web UI available at) (?:http|https):\\/\\/[\\S]+:([\\d]+)\n?";
boost::regex s_proxyPortRegex("Session proxy listening on ([\\d]+)(\\shttps)?\n");
boost::regex s_vscodeKeyRegex("(?:No authentication|Password is ([\\w]+)\n)");

boost::mutex s_mutex; // controls access to both these maps keyed off of clientInitId
std::map<std::string, boost::shared_ptr<http::AsyncConnection>> s_connectionInfoConnections;
std::map<std::string, boost::shared_ptr<ConnectionStatus>> s_connectionStatusMessages;

collection::LruCache<std::string, std::string> s_sessionProxyPortCache(2000);
collection::LruCache<std::string, SessionJobInfo> s_sessionJobInfoCache(2000);
collection::LruCache<std::string, std::string> s_jupyterSessionTokens(2000);
collection::LruCache<std::string, std::string> s_vscodeSessionKeys(2000);
collection::LruCache<std::string, std::string> s_positronSessionTokens(2000);

// Created for each getLauncherSessionJobInfo call made to get the ip-address/port info from
// the launcher for a given job. This is an expensive operation so we avoid making duplicate requests
// with a map of session-id/username keys to a list of pending requests.
class JobInfoRequest
{
public:

   JobInfoRequest(const std::string& sessionKey,
                  const SessionJobInfoHandler& handler,
                  const http::ErrorHandler& errorHandler,
                  const std::string& reason) :
                        sessionKey(sessionKey),
                        handler(handler),
                        errorHandler(errorHandler),
                        reason(reason)
   {}

   virtual ~JobInfoRequest() {}

   std::string sessionKey;
   SessionJobInfoHandler handler;
   http::ErrorHandler errorHandler;
   std::string reason;
};

// Tracks the list of outstanding requests using a shared_ptr
class JobInfoRequestManager
{
public:

   JobInfoRequestManager() {}

   virtual ~JobInfoRequestManager() {}

   std::vector<boost::shared_ptr<JobInfoRequest>> pendingRequests;
   std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
};

// Store the list of pending JobInfoRequests for each JobInfoRequestManager in this map to
// avoid redundant requests for getLauncherSessionInfo.
std::mutex s_jobInfoMutex;
std::map<std::string, boost::shared_ptr<JobInfoRequestManager>> s_pendingJobInfoRequests;

boost::shared_ptr<JobInfoRequest> createJobInfoRequest(const std::string& sessionCacheKey,
                                                       const SessionJobInfoHandler& onSessionJobInfo,
                                                       const http::ErrorHandler& onSessionJobInfoError,
                                                       const std::string& reason,
                                                       bool* pSendRequest)
{
   std::lock_guard<std::mutex> guard(s_jobInfoMutex);
   static std::chrono::seconds s_jobInfoMaxWait(60); // how long to wait for a previous getJobSessionEndpoints request before retrying...

   boost::shared_ptr<JobInfoRequest> newRequest = boost::shared_ptr<JobInfoRequest>(new JobInfoRequest(sessionCacheKey,
                                        onSessionJobInfo, onSessionJobInfoError, reason));

   boost::shared_ptr<JobInfoRequestManager> requestMgr;

   auto it = s_pendingJobInfoRequests.find(sessionCacheKey);
   if (it == s_pendingJobInfoRequests.end())
   {
      *pSendRequest = true;

      requestMgr = boost::shared_ptr<JobInfoRequestManager>(new JobInfoRequestManager());
      s_pendingJobInfoRequests[sessionCacheKey] = requestMgr;
   }
   else
   {
      requestMgr = it->second;

      std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
      // Resend the request if too much time has passed... if both end up responding, the first will
      // remove the JobInfoRequest so the 2nd knows not to bother responding.
      if (now - requestMgr->startTime > s_jobInfoMaxWait)
      {
         LOG_DEBUG_MESSAGE("Resending job info request for: " + sessionCacheKey + " after previous request timed out");
         *pSendRequest = true;
         requestMgr->startTime = std::chrono::steady_clock::now();
      }
      else
         *pSendRequest = false;
   }
   requestMgr->pendingRequests.push_back(newRequest);

   return newRequest;
}

// Once we get the endpoints - the SessionJobInfo, call each of the pending request handlers with the result.
void sendJobInfoSuccessResponse(const std::string& key, boost::shared_ptr<JobInfoRequest> jobInfoRequest,
                                const std::string& sessionId, const std::string& username,
                                SessionJobInfo& jobInfo)
{
   // First cache the job info to avoid having the Lru mutex and this one at the same time
   cacheSessionJobInfo(sessionId, username, jobInfo);

   std::lock_guard<std::mutex> guard(s_jobInfoMutex);

   auto mgrIt = s_pendingJobInfoRequests.find(key);
   if (mgrIt == s_pendingJobInfoRequests.end())
   {
      LOG_DEBUG_MESSAGE("Received delayed job info response - client request already completed for: " + username + ":" + sessionId);
      return;
   }
   boost::shared_ptr<JobInfoRequestManager> mgr = mgrIt->second;

   if (mgr->pendingRequests.size() > 1)
      LOG_DEBUG_MESSAGE("Sending batch response for: " + std::to_string(mgr->pendingRequests.size()) +
                        " job info requests for: " + username + ":" + sessionId);

   for (auto reqIt = mgr->pendingRequests.begin(); reqIt != mgr->pendingRequests.end(); ++reqIt)
   {
      boost::shared_ptr<JobInfoRequest> jobReq = *reqIt;
      jobReq->handler(jobInfo, false);
   }

   s_pendingJobInfoRequests.erase(mgrIt);
}

void sendJobInfoErrorResponse(const std::string& key, boost::shared_ptr<JobInfoRequest> jobInfoRequest,
                              const std::string& sessionId, const std::string& username,
                              core::Error error)
{
   std::lock_guard<std::mutex> guard(s_jobInfoMutex);

   auto mgrIt = s_pendingJobInfoRequests.find(key);
   if (mgrIt == s_pendingJobInfoRequests.end())
   {
      LOG_DEBUG_MESSAGE("Received delayed job info error response - client request already completed for: " + username + ":" + sessionId);
      return;
   }
   boost::shared_ptr<JobInfoRequestManager> mgr = mgrIt->second;

   for (auto reqIt = mgr->pendingRequests.begin(); reqIt != mgr->pendingRequests.end(); ++reqIt)
   {
      boost::shared_ptr<JobInfoRequest> jobReq = *reqIt;
      jobReq->errorHandler(error);
   }

   s_pendingJobInfoRequests.erase(mgrIt);
}

void redirectToHomePage(const boost::shared_ptr<AsyncConnectionContext>& pContext, bool resumeSession)
{
   std::string homeUrl = session::workspaces::workspacesHomeUrlPath();
   http::Response& response = pContext->connection()->response();

   if (!pContext->context().scope.isJupyter() &&
       !pContext->context().scope.isVSCode() &&
       !pContext->context().scope.isPositron())
   {
      // regular R IDE sessions redirect via a JSON RPC mechanism
      if (resumeSession && !pContext->context().scope.isWorkspaces())
      {
         // append session id to the home url so the home page will prompt the user
         // to restart this particular session
         homeUrl += "?resumeSession=" + pContext->context().scope.id();
         homeUrl += "&projectId=" + pContext->context().scope.projectId().asString();
      }

      LOG_DEBUG_MESSAGE("JSON rpc redirect to home page: " + homeUrl);

      core::json::setJsonRpcRedirectError(Error(core::json::errc::LaunchParametersMissing, ERROR_LOCATION),
                                          homeUrl,
                                          &response);
   }
   else
   {
      LOG_DEBUG_MESSAGE("Jupyter/vscode - session: redirecting to home page: " + homeUrl);

      // other sessions have no RStudio IDE code running, so we just redirect the browser
      // directly back to the home page
      response.setMovedTemporarily(pContext->connection()->request(), homeUrl);
      response.setHeader(kRStudioNoTransformRedirect, "1");
   }

   pContext->connection()->writeResponse();
}

int removeConnectionStatusConnection(const std::string& clientInitId)
{
   int numRemovedConns = 0;
   LOCK_MUTEX(s_mutex)
   {
      numRemovedConns = s_connectionInfoConnections.erase(clientInitId);
      s_connectionStatusMessages.erase(clientInitId);
   }
   END_LOCK_MUTEX
   return numRemovedConns;
}

void writeRetryConnectionStatus(const std::string& clientInitId,
                                const boost::shared_ptr<http::AsyncConnection>& pConnection)
{
   json::Object responseObj;
   responseObj["id"] = 0;
   responseObj["message"] = "Launching...";
   responseObj["retryMillis"] = 100;

   json::JsonRpcResponse response;
   response.setResult(responseObj);
   response.setField(kEventsPending, "false");

   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();

}

void writeConnectionStatusToConnection(const std::string& clientInitId,
                                       const boost::shared_ptr<ConnectionStatus>& pStatus,
                                       const boost::shared_ptr<http::AsyncConnection>& pConnection)
{
   std::pair<std::string, std::string> connectionInfo = pStatus->message();

   LOG_DEBUG_MESSAGE("Reply to getJobConnectionStatus for clientInitId: " + clientInitId + " status: " + connectionInfo.second);

   json::Object responseObj;
   responseObj["id"] = connectionInfo.first;
   responseObj["message"] = connectionInfo.second;

   json::JsonRpcResponse response;
   response.setResult(responseObj);
   response.setField(kEventsPending, "false");

   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();

}

void emitConnectionStatusInfo(const boost::shared_ptr<AsyncConnectionContext>& pContext,
                              const std::string& message)
{
   const std::string& clientInitId = pContext->clientInitId();

   if (clientInitId.empty())
      return;

   boost::shared_ptr<ConnectionStatus> pStatus;
   boost::shared_ptr<http::AsyncConnection> pConnection;

   LOCK_MUTEX(s_mutex)
   {
      auto statusIter = s_connectionStatusMessages.find(clientInitId);
      if (statusIter != s_connectionStatusMessages.end())
      {
         pStatus = statusIter->second;
         if (pStatus)
         {
            pStatus->setMessage(message);
         }
         else
         {
            pStatus.reset(new ConnectionStatus(message));
         }
      }
      else
      {
         pStatus.reset(new ConnectionStatus(message));
         s_connectionStatusMessages[clientInitId] = pStatus;
      }

      auto connIter = s_connectionInfoConnections.find(clientInitId);
      if (connIter != s_connectionInfoConnections.end())
      {
         pConnection = connIter->second;
         s_connectionInfoConnections.erase(connIter);
      }
      // The empty status is a signal that client_init has just responded
      if (message.empty() && statusIter != s_connectionStatusMessages.end())
         s_connectionStatusMessages.erase(statusIter);
   }
   END_LOCK_MUTEX

   if (pConnection)
      writeConnectionStatusToConnection(clientInitId, pStatus, pConnection);
   else
      LOG_DEBUG_MESSAGE("Changed server cache of connection status for session: " + pContext->sessionIdentifier() + " to: " + message);
}

boost::posix_time::time_duration authExpirationDuration()
{
   if (options().authTimeoutMinutes() > 0)
   {
      return boost::posix_time::minutes(options().authTimeoutMinutes());
   }
   else
   {
      return boost::posix_time::minutes(options().authStaySignedInDays() * kMinutesPerDay);
   }
}

void removeProxyPortPrefixFromRedirectUrl(http::Response& response)
{
   std::string location = response.headerValue("location");
   if (!location.empty())
   {
      boost::smatch match;
      // no_mod_m flag to turn off multiline mode for '^' to match start of string only
      boost::regex removeProxyPortRegex("^(/proxy/[0-9]+)/(.*/)?s/[0-9a-z]+/p/[0-9a-z]{8}/", boost::regex_constants::no_mod_m);
      regex_utils::search(location, match, removeProxyPortRegex);
      if (match[1].matched)
         response.setHeader("location", location.substr(match[1].str().length()));
   }
}

void handleWriteResponseForUpgrade(
   boost::shared_ptr<AsyncConnectionContext>& pContext,
   boost::shared_ptr<http::IAsyncClient>& pClient,
   const boost::system::error_code& error,
   size_t bytes_transferred)
{
   // cast to generic socket types
   boost::shared_ptr<http::Socket> ptrClient =
      boost::static_pointer_cast<http::Socket>(pContext->connection());
   boost::shared_ptr<http::Socket> ptrServer =
      boost::static_pointer_cast<http::Socket>(pClient);

   if (error)
   {
      LOG_ERROR_MESSAGE("Error during write response for upgrade: " + error.message());
      return;
   }
   LOG_DEBUG_MESSAGE("WebSocket upgrade response written successfully (" +
                     std::to_string(bytes_transferred) + " bytes)");

   auth::handler::UserSession::addUserSessionConnection(pContext->context().username);

   // connect the sockets
   http::SocketProxy::create(ptrClient, ptrServer,
                             boost::bind(checkForValidUserSession, pContext->context().username),
                             boost::bind(socketConnectionClosed, pContext->context().username));
}

void handleLauncherProxyResponse(const boost::shared_ptr<AsyncConnectionContext>& pContext,
                                 const boost::shared_ptr<http::IAsyncClient>& pClient,
                                 const http::Response& response,
                                 const rstudio::job_launcher::client::SessionEndpoint& endpoint)
{
   LOG_DEBUG_MESSAGE("--- launcher proxy response from: " +
                     core::http::URL::formatAddress(endpoint.protocol, endpoint.host, endpoint.port) + pContext->request()->debugInfoFinal() +
                     " with status: " + std::to_string(response.statusCode()) + " - " + response.statusMessage());

   // cache the endpoint for this particular session so future requests
   // can be proxied immediately instead of going through the job launcher APIs to get the address information
   job_launcher::cacheSessionEndpoint(pContext->sessionIdentifier(), pContext->context().username, endpoint);

   // now that the endpoint is cached, actually handle the response
   // if there was a launch pending then remove it
   sessionManager().removePendingLaunch(pContext->context());   

   // write the response
   if (pContext->context().scope.isJupyter() ||
       pContext->context().scope.isVSCode() ||
       pContext->context().scope.isPositron())
   {
      // check for upgrade to websockets
      if (response.statusCode() == http::status::SwitchingProtocols ||
          http::util::isWSUpgradeRequest(pClient->request()))
      {
         LOG_DEBUG_MESSAGE("Request upgrading to websocket: " + pContext->request()->debugInfo());
         pContext->connection()->writeResponse(response, false, http::Headers(), boost::bind(
            handleWriteResponseForUpgrade,
            pContext,
            pClient,
            _1,
            _2
         ));
      }
      else
      {
         // when proxying Jupyter/VS Code URLs we need to make sure not to rewrite redirects
         // to ensure that the traffic is successfully proxied
         http::Response alteredResponse;
         alteredResponse.assign(response);
         alteredResponse.setHeader(kRStudioNoTransformRedirect, "1");

         // we need to strip the '/proxy/<port>/` prefix that is added to redirects by code-server's
         // proxy handling, as it results in a url like '/proxy/<port>/s/<session-id>/p/<obfuscated-port>'
         // this has not been observed in our ms vscode-server fork and so can be removed when
         // we stop supporting code-server
         if (alteredResponse.statusCode() == 302 &&
            (pContext->context().scope.isVSCode() || pContext->context().scope.isPositron()))
            removeProxyPortPrefixFromRedirectUrl(alteredResponse);

         // remove transfer-encoding if present, since we are delivering this response in one-shot
         // (regardless of whether or not upstream sent it to us chunked)
         if (boost::iequals(alteredResponse.headerValue("Transfer-Encoding"), "chunked"))
            alteredResponse.removeHeader("Transfer-Encoding");

         http::Request& request = *pContext->request();
         std::string baseAddress = request.headerValue(kSessionBaseUrlHeader);
         if (!baseAddress.empty() && request.rootPath() == kRequestDefaultRootPath)
         {
            // stamp the base address on a response cookie to ensure we always have access to it
            // we persist the cookie so that users can link directly to the session if they wish
            // and be able to access it properly after closing their browser session
            bool isSecure = options().authCookiesForceSecure() ||
                            options().getOverlayOption("ssl-enabled") == "1" ||
                            pContext->request()->isSecure();

            http::Cookie cookie(*pContext->request().get(),
                                kBaseAddressCookie,
                                baseAddress,
                                baseAddress,
                                options().wwwSameSite(),
                                true, // HTTP only
                                isSecure);
            cookie.setExpires(authExpirationDuration());
            alteredResponse.addCookie(cookie);
         }

         // copy over auth cookies that were refreshed
         // we do this for JupyterLab/VSCode because the notebook plugin handles refreshing auth credentials
         // currently there is no JupyterLab/VSCode plugin, so for now we just always refresh auth when the user
         // has a JupyterLab/VSCode session open (it never expires), as we have no effective way to determine
         // if the session is in use, and we do not want to force users to log in again while using the session
         // we also do this for Jupyter Notebook sessions that were authorized that did not present with a user id cookie
         // this can only occur in proxied auth, and this works around the case where the user id cookie will mysteriously
         // disappear during startup of a Jupyter Notebook
         bool copyAuthCookies = (pContext->context().scope.isJupyterLab() ||
                                 pContext->context().scope.isVSCode()) ||
               (pContext->context().scope.isJupyterNotebook() &&
                pContext->request()->cookieValue(kUserIdCookie).empty());
         http::Headers extraHeaders = copyAuthCookies ?
                  getAuthCookies(pContext->connection()->response()) :
                  http::Headers();

         // copy over port token cookie if we haven't sent it yet
         if ((pContext->context().scope.isVSCode() || pContext->context().scope.isPositron()) &&
             pContext->request()->cookieValue(kPortTokenCookie).empty())
         {
            http::Headers portTokenCookie =
                pContext->connection()->response().getCookies({kPortTokenCookie});
            if (!portTokenCookie.empty())
               extraHeaders.push_back(*portTokenCookie.begin());
         }

         pContext->connection()->writeResponse(alteredResponse,
                                               true,
                                               extraHeaders);
      }
   }
   else
   {
      // ensure authorization cookies that were automatically refreshed as part of this
      // request are stamped on the response
      pContext->connection()->writeResponse(response,
                                            true,
                                            getAuthCookies(pContext->connection()->response()));
   }

   if (pContext->requestType() == RequestType::ClientInit)
      emitConnectionStatusInfo(pContext, std::string());
}

bool handleInvalidSessionExit(const boost::shared_ptr<AsyncConnectionContext>& pContext,
                              int exitCode)
{
   if (exitCode == SESSION_EXIT_SCOPE_INVALID_SESSION ||
       exitCode == SESSION_EXIT_SCOPE_INVALID_PROJECT ||
       exitCode == SESSION_EXIT_SCOPE_MISSING_PROJECT)
   {
      switch (pContext->requestType())
      {
         case RequestType::Rpc:
         case RequestType::ClientInit:
         {
            json::Object clJson;
            clJson["scope_path"] = r_util::urlPathForSessionScope(pContext->context().scope);
            clJson["scope_state"] = safe_convert::numberToString(
                     exitCode - SESSION_EXIT_CODE_OFFSET);
            clJson["project"] = pContext->context().scope.project();
            clJson["id"] = pContext->context().scope.id();
            json::JsonRpcResponse jsonRpcResponse;
            jsonRpcResponse.setError(core::json::errc::InvalidSession, clJson);
            json::setJsonRpcResponse(jsonRpcResponse, &(pContext->connection()->response()));
            break;
         }
         case RequestType::Content:
         {
            if (exitCode == SESSION_EXIT_SCOPE_MISSING_PROJECT)
               pContext->connection()->response().setError(http::status::NotFound, "Project not found");
            else
               pContext->connection()->response().setStatusCode(http::status::ServiceUnavailable);
            break;
         }
         case RequestType::Events:
         {
            json::setJsonRpcError(
               Error(core::json::errc::Unavailable, ERROR_LOCATION),
               &(pContext->connection()->response()));
            break;
         }
      }

      sessionManager().removePendingLaunch(pContext->context(), false, "Session process exited with code: " + std::to_string(exitCode));
      pContext->connection()->writeResponse();
      return true;
   }

   return false;
}

void proxyToLauncherEndpoints(const boost::shared_ptr<AsyncConnectionContext>& pContext,
                              const boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints>& pSessionEndpoints,
                              const http::ErrorHandler& errorHandler)
{
   rstudio::job_launcher::client::SessionEndpoint endpoint = pSessionEndpoints->front();
   pSessionEndpoints->pop_front();

   bool isLocal = false, isAsync = false;

   int connectionTimeout = getServerIntOption(kLauncherSessionsConnectionTimeoutSeconds, 0);
   const boost::posix_time::time_duration& timeoutDuration = connectionTimeout == 0 ?
                                                               boost::posix_time::time_duration(boost::posix_time::pos_infin) :
                                                               boost::posix_time::seconds(connectionTimeout);

   // construct client with or without a connection timeout depending on server setting
   // the purpose of the connection timeout is to prevent unreachable hosts from stalling
   // connections for lengthy periods of time (as the default connection timeout on most systems is very long)
   boost::shared_ptr<http::IAsyncClient> pClient;
   if ((pContext->context().scope.isJupyter() || pContext->context().scope.isVSCode() || pContext->context().scope.isPositron()) &&
       http::util::isWSUpgradeRequest(*pContext->request().get()))
   {
      isLocal = true;
      isAsync = true;
      // Jupyter/VSCode sessions can use websockets in their normal communication path
      // for R sessions, these are handled in proxyLocalHostRequest, but here we need
      // to explicitly use a LocalhostAsyncClient to ensure that the connection
      // is kept open so the websocket traffic can flow
      if (endpoint.protocol == "https")
      {
         pClient.reset(new server_core::http::LocalhostAsyncClientSsl(pContext->connection()->ioContext(),
                                                                      endpoint.host,
                                                                      endpoint.port,
                                                                      server::getServerBoolOption(kSessionSslVerifyCerts),
                                                                      pContext->sessionSslCert(),
                                                                      timeoutDuration,
                                                                      "",
                                                                      getSessionSslVerifyAddress()));
      }
      else
      {
         pClient.reset(new server_core::http::LocalhostAsyncClient(pContext->connection()->ioContext(),
                                                                   endpoint.host,
                                                                   endpoint.port,
                                                                   timeoutDuration));
      }
   }
   else
   {
      if (endpoint.protocol == "https")
      {
         pClient.reset(new http::TcpIpAsyncClientSsl(pContext->connection()->ioContext(),
                                                     endpoint.host,
                                                     endpoint.port,
                                                     server::getServerBoolOption(kSessionSslVerifyCerts),
                                                     pContext->sessionSslCert(),
                                                     timeoutDuration,
                                                     "",
                                                     getSessionSslVerifyAddress()));
      }
      else
      {
         pClient.reset(new http::TcpIpAsyncClient(pContext->connection()->ioContext(),
                                                  endpoint.host,
                                                  endpoint.port,
                                                  timeoutDuration));
      }
   }

   // Ensure handlers on both client and proxied connections run on one thread for openssl
   pClient->setStrand(&(pContext->connection()->getStrand()));

   // assign request
   pClient->request().assign(*pContext->request());

   if (!pContext->context().scope.isJupyter() && 
       !pContext->context().scope.isVSCode() && 
       !pContext->context().scope.isPositron())
   {
      // sign the request - will be verified by the session process that the message belongs to the user
      // and that it is reputable
      Error error = job_launcher::signRequest(pClient->request());
      if (error)
      {
         error.addProperty("description", "Error signing Launcher session request");
         errorHandler(error);
         return;
      }
   }

   // proxy the request
   emitConnectionStatusInfo(pContext,
                            "Connecting to session at " + core::http::URL::formatHostPort(endpoint.host, endpoint.port));

   LOG_DEBUG_MESSAGE("- Start proxy to launcher endpoint: " +
                     core::http::URL::formatAddress(endpoint.protocol, endpoint.host, endpoint.port) +
                     pContext->request()->debugInfo() + (isAsync ? " (async)" : "") + (isLocal ? " (local)" : ""));

   boost::shared_ptr<http::ChunkProxy> chunkProxy;
   if (!pContext->context().scope.isVSCode() && !pContext->context().scope.isPositron())
   {
      // code-server sends all of its regular traffic via chunked encoding, which can cause us problems
      // because we need to modify headers on the response, and our chunked encoding support
      // assumes that the response headers are written as is
      // to work around this, we simply resend traffic as non-chunked responses, and thus do not
      // create a chunk proxy for vscode sessions
      chunkProxy.reset(new http::ChunkProxy(pContext->connection()));
      chunkProxy->proxy(pClient);
   }
   pClient->setConnectHandler(boost::bind(&AsyncConnectionContext::invokeClientHandler, pContext, pClient));
   pClient->execute(boost::bind(handleLauncherProxyResponse, pContext, pClient, _1, endpoint),
   [=](const Error& error)
   {
     // if this was an events request, just fail out silently
     // otherwise, we would attempt to relaunch the session
     // this is generally the correct behavior, but get_events is a long poll,
     // so when a session exits (legitimately) this error callback will be invoked
     if (pContext->requestType() == RequestType::Events)
        return;

      // try all endpoints before retrying them all again via exponential backoff
      if (pSessionEndpoints->size() != 0)
      {
         LOG_DEBUG_MESSAGE("--- Error from launcher endpoint (retrying): " +
                           core::http::URL::formatAddress(endpoint.protocol, endpoint.host, endpoint.port) +
                           " error: " + error.getSummary());

         proxyToLauncherEndpoints(pContext, pSessionEndpoints, errorHandler);
      }
      else
      {
         LOG_DEBUG_MESSAGE("--- Final error from launcher endpoint: " +
                           core::http::URL::formatAddress(endpoint.protocol, endpoint.host, endpoint.port) +
                           " error: " + error.getSummary());

         errorHandler(error);

         if (pContext->requestType() == RequestType::ClientInit)
         {
            // Note: this closes the get_job_connection_status connection without responding to it
            // that's probably ok because the client will close it's end of that connection when it receives the error
            // but I would also see no harm in replacing this with a call to writeConnectionStatusToConnection 
            removeConnectionStatusConnection(pContext->clientInitId());
         }
      }
   });
}

void proxyToLauncherSession(const boost::shared_ptr<AsyncConnectionContext>& pContext,
                            const boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints>& pSessionEndpoints,
                            const http::ErrorHandler& errorHandler,
                            bool retry = true)

{
   auto proxyEndpoints = [=](const http::ErrorHandler& onError)
   {
      // make a modifiable copy of the passed in session endpoints
      boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints> pEndpoints =
            boost::make_shared<rstudio::job_launcher::client::SessionEndpoints>(*pSessionEndpoints);

      auto getSessionAuth = [=](const boost::regex& regex, const boost::function<void(const std::string&)>& proxySession)
      {
         LOG_DEBUG_MESSAGE("Getting session auth for session: " + pContext->sessionIdentifier() + " username: " + pContext->context().username);

         job_launcher::launcherClient()->getSessionJob(pContext->sessionIdentifier(),
                                                       pContext->context().username,
                                                       false, false,
         [=](const rstudio::job_launcher::impls::JobPtr& pJob)
         {
            boost::shared_ptr<std::string> pOutput(new std::string());
            job_launcher::launcherClient()->getJobOutput(pJob->id, pContext->context().username,
            [=](const json::Object& outputJson)
            {
               std::string output;
               Error error = json::readObject(outputJson, "output", output);
               if (error)
               {
                  errorHandler(systemError(boost::system::errc::protocol_error,
                                          "Could not parse output json from job output stream: " +
                                             outputJson.write(),
                                          ERROR_LOCATION));
                  return false;
               }

               const bool isVsCode = pContext->context().scope.isVSCode();
               const bool isJupyter = pContext->context().scope.isJupyter();

               (*pOutput) += output;

               boost::smatch matches;
               if (boost::regex_search(*pOutput, matches, regex))
               {
                  if (isVsCode)
                     proxySession(matches[1]);
                  else if (matches.size() > 2)
                  {
                     if (matches[2].matched)
                        proxySession(matches[2]);
                     else
                     {
                        // We matched the Jupyter URL but there was no token which means
                        // it was turned off in the Jupyter config. Pass empty string for auth.
                        proxySession("");
                        if (isJupyter)
                           LOG_WARNING_MESSAGE("Connecting to a Jupyter session without a token for user " + pContext->context().username +
                           ". This may be an insecure configuration when Jupyter sessions are directly accessible over the network. "
                           "To resolve this, remove ServerApp.token='' or NotebookApp.token='' from the Jupyter settings.");
                     }
                  }

                  return false;
               }

               // newer versions of code-server require setting the password in an env var,
               // which means we have to calculate the password instead of retrieving it from output
               if (isVsCode)
               {
                  std::string password;
                  Error error = code_server::sessionPassword(pContext->sessionIdentifier(), pContext->context().username, &password);
                  if (error)
                     LOG_ERROR(error);

                  proxySession(password);
                  return false;
               }

               return true;
            }, errorHandler);
         }, errorHandler);
      };

      // proxy the request
      if (pContext->context().scope.isJupyter())
      {
         auto proxySession = [=](const std::string& token)
         {
            // If tokens are disabled, the token string will be empty.
            if (token != "")
            {
               // stamp the auth token on the request
               pContext->request()->setUri(http::util::addQueryParam(pContext->request()->uri(),
                                                                     "token=" + token));
            }

            // cache token for later quick retrieval
            s_jupyterSessionTokens.insert(pContext->sessionIdentifier(), token);

            // perform proxy
            proxyToLauncherEndpoints(pContext, pEndpoints, errorHandler);
         };

         // we need to modify the request to ensure it has the correct access token
         // we check the cache first, but if it's not available we will have to fetch it from the job's output
         std::string token;
         if (s_jupyterSessionTokens.get(pContext->sessionIdentifier(), &token))
         {
            proxySession(token);
         }
         else
         {
            getSessionAuth(boost::regex(s_jupyterUrlRegex), proxySession);
         }
      }
      else if (pContext->context().scope.isVSCode())
      {
         auto proxySession = [=](const std::string& key, bool transform = true)
         {
            std::string authKey = key;
            if (transform)
            {
               Error error = core::system::crypto::sha256(key, &authKey);
               if (error)
               {
                  LOG_ERROR(error);
               }
               else
               {
                  authKey = boost::algorithm::hex(authKey);
                  boost::algorithm::to_lower(authKey);
               }
            }

            // Remove old auth key cookie if already present
            std::string oldCookie = pContext->request()->cookieValue(vscode::codeServerVersion().authKeyCookieName());
            if (!oldCookie.empty())
            {
               pContext->request()->removeCookie(vscode::codeServerVersion().authKeyCookieName());
            }

            // stamp the auth key cookie on the request
            pContext->request()->addCookie(
                vscode::codeServerVersion().authKeyCookieName(), authKey);

            // cache key for later quick retrieval
            s_vscodeSessionKeys.insert(pContext->sessionIdentifier(), authKey);

            // perform proxy
            proxyToLauncherEndpoints(pContext, pEndpoints, errorHandler);
         };

         // we need to modify the request to ensure it has the correct auth key
         // we check the cache first, but if it's not available we will have to either
         // 1. for pwb code server, use the password generated from the session id
         // 2. for old code server versions, fetch it from the job's output (prior to code-server version 3.4.0)
         // 3. or we will have to generate the password using the secure-cookie-key (code-server version 3.4.0+)
         std::string key;
         if (s_vscodeSessionKeys.get(pContext->sessionIdentifier(), &key))
         {
            proxySession(key, false);
         }
         else
         {
            if (vscode::codeServerVersion().isPWBCodeServer())
            {
               std::string password;
               Error error = code_server::sessionPassword(pContext->sessionIdentifier(), pContext->context().username, &password);
               if (error)
                  LOG_ERROR(error);
               else
               {
                  proxySession(password, false);
               }
            }
            else
               getSessionAuth(s_vscodeKeyRegex, proxySession);
         }
      }
      else if (pContext->context().scope.isPositron())
      {
         auto proxySession = [=](const std::string& token)
         {
            // If tokens are disabled, the token string will be empty.
            if (token != "")
            {
               // stamp the auth token on the request
               pContext->request()->addCookie("vscode-tkn", token);
            }

            // cache token for later quick retrieval
            s_positronSessionTokens.insert(pContext->sessionIdentifier(), token);

            // perform proxy
            proxyToLauncherEndpoints(pContext, pEndpoints, errorHandler);
         };

         // we need to modify the request to ensure it has the correct access token
         // we check the cache first, but if it's not available we will have to fetch it from the job's output
         std::string token;
         if (s_positronSessionTokens.get(pContext->sessionIdentifier(), &token))
         {
            proxySession(token);
         }
         else
         {
            getSessionAuth(boost::regex(s_positronUrlRegex), proxySession);
         }
      }
      else
         proxyToLauncherEndpoints(pContext, pEndpoints, onError);
   };

   auto retryProxyEndpoints = [=](ExponentialBackoffPtr pBackoff)
   {
      // proxy the request
      proxyEndpoints(
       [=](const Error& error)
       {
          // this error indicates that connections to all of the session endpoints failed
          // retry them all on an exponential backoff timer
          bool keepTrying = pBackoff->next();
          if (!keepTrying)
          {
             errorHandler(error);
          }
      });
   };

   if (retry)
   {
      ExponentialBackoffPtr exponentialBackoff =
            boost::make_shared<ExponentialBackoff>(pContext->connection()->ioContext(),
                                                   boost::posix_time::milliseconds(100),
                                                   boost::posix_time::milliseconds(5000),
                                                   retryProxyEndpoints);

      exponentialBackoff->next();
   }
   else
   {
      proxyEndpoints(errorHandler);
   }
}

boost::regex getPortRegexForJob(const rstudio::job_launcher::impls::JobPtr& pJob)
{
   boost::regex portRegex;
   if (pJob->hasTag(kLauncherJupyterSessionTag))
      portRegex = s_jupyterUrlRegex;
   else if (pJob->hasTag(kLauncherVSCodeSessionTag))
      portRegex = s_vscodePortRegex;
   else if (pJob->hasTag(kLauncherPositronSessionTag))
      portRegex = s_positronUrlRegex;
   else if (pJob->hasTag(kLauncherRSessionTag))
      portRegex = job_launcher::kRSessionPortRegex;
   else
   {
      LOG_ERROR_MESSAGE("Unrecognized job type for editor session");
      portRegex = job_launcher::kRSessionPortRegex;
   }
   return portRegex;
}

void proxyToLauncherSession(const boost::shared_ptr<AsyncConnectionContext>& pContext,
                            const http::ErrorHandler& errorHandler)
{
   boost::shared_ptr<bool> launchedSession = boost::make_shared<bool>(false);
   boost::shared_ptr<std::string> jobId = boost::make_shared<std::string>();

   LOG_DEBUG_MESSAGE("Fetching session ips from launcher for id: " + pContext->sessionIdentifier() + " user: " + pContext->context().username + " request: " + pContext->request()->debugInfo());

   auto fetchEndpoints = [=](ExponentialBackoffPtr pBackoff)
   {
      auto onSessionEndpoints = [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints,
                                    const rstudio::job_launcher::impls::JobPtr& pJob)
      {
         if (endpoints.size() != 0)
         {
            boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints> pSessionEndpoints(
                     new rstudio::job_launcher::client::SessionEndpoints());
            *pSessionEndpoints = endpoints;

            SessionJobInfo jobInfo;

            if (isSessionSslEnabled(pContext->context().scope.isVSCode()))
            {
               // It's awkward to figure out the HTTPs status from the output for vscode/jupyter and for rsessions,
               // if ssl is enabled, we should connect with ssl even if we could not parse the output
               for (rstudio::job_launcher::client::SessionEndpoint& endpoint: *pSessionEndpoints)
                  endpoint.protocol = "https";

               // If we configured this job with an auto sessionSsl cert, update the cache when we get the new endpoints.
               // Although the certs are cached when the job is created, we might have started the job from another
               // server in the cluster. This ensures we don't use stale cached session ssl certs.
               if (useSessionSslAutoCert())
               {
                  jobInfo.sessionSslCert = getJobSessionSslCert(pJob, pContext->sessionIdentifier(),
                                                                  pContext->context().username);
                  if (!jobInfo.sessionSslCert.empty())
                     pContext->setSessionSslCert(jobInfo.sessionSslCert);
                  else
                  {
                     errorHandler(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
                     return;
                  }
               }
            }

            jobInfo.endpoints = *pSessionEndpoints;
            jobInfo.editor = job_launcher::getEditorFromJob(pJob);
            jobInfo.submissionTime = pJob->submissionTime;
            cacheSessionJobInfo(pContext->sessionIdentifier(), pContext->context().username, jobInfo);

            // with new endpoints, we might need to proxy to load balance to another server
            if (session_proxy::applyProxyFilter(pContext->connection(), pContext->request(), pContext->context()))
               return;

            // attempt to proxy to the session endpoints (one at a time)
            // failing out if all of them fail
            proxyToLauncherSession(pContext, pSessionEndpoints, errorHandler);
            return;
         }
      };

      auto onSessionEndpointsError = [=](const Error& error)
      {
         LOG_DEBUG_MESSAGE("Error in request for session endpoints: " + error.asString());

         if (error.getCode() != rstudio::job_launcher::client::errc::ObjectNotFound)
         {
            // some unexpected launcher error occurred - bubble it up
            errorHandler(error);
            return;
         }


         if (!*launchedSession)
         {
            LOG_DEBUG_MESSAGE("No session endpoints - checking session job: " + error.asString());

            auto streamJobStatus = [=](const std::string& jobId)
            {
               // wait for the job to start by streaming its status
               Error error = job_launcher::launcherClient()->getJobStatus(jobId, pContext->context().username,
                [=](const std::string& jobStatus, const std::string& statusMessage)
                {
                   emitConnectionStatusInfo(pContext,
                                            "Waiting for job to start. Current status: " +
                                               jobStatus + "\n" + statusMessage);

                   // we simply check that the job has changed status here, because it
                   // can either start running or fail. either way, we handle this
                   // when checking for the job's endpoints
                   if (jobStatus != rstudio::job_launcher::impls::Job::Status::Pending)
                   {
                      // continue checking for job's endpoints on a timer
                      bool keepTrying = pBackoff->next();
                      if (!keepTrying)
                      {
                         errorHandler(Error(server::errc::SessionUnavailableError, ERROR_LOCATION));
                      }

                      // cancel the stream
                      return false;
                   }

                   // keep streaming as we have not gotten a job status transition yet
                   return true;

                }, errorHandler);

                if (error)
                {
                   errorHandler(error);
                   return;
                }
            };

            // check to see if the job has already been created (job with status pending, running, or finished)
            // this is possible if the job was created via workspaces or some other call to the new session rpc
            // if it is finished, check if was just started and treat that as a failed session launch.
            Error error = job_launcher::launcherClient()->getSessionJob(pContext->sessionIdentifier(),
                                                                        pContext->context().username,
                                                                        true, true,
             [=](const rstudio::job_launcher::impls::JobPtr& pJob)
             {
                if (rstudio::job_launcher::impls::Job::Status::isTerminal(pJob->status))
                {
                   boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
                   boost::posix_time::ptime recentTime = now - boost::posix_time::minutes(1);
                   if (pJob->submissionTime > recentTime)
                   {
                      LOG_DEBUG_MESSAGE("Found recent session job exited with jobId: " + pJob->id + " - handling failed session start");

                      redirectToHomePage(pContext, false);
                   }
                   else
                   {
                      boost::posix_time::time_duration td = now - pJob->submissionTime;
                      LOG_DEBUG_MESSAGE("Found session job that exited: " +
                                        boost::posix_time::to_simple_string(td) +
                                        " ago - jobId: " + pJob->id + " redirect to resume session");


                      redirectToHomePage(pContext, true);
                      return;
                   }
                }
                else
                {
                   // session already launched
                   *launchedSession = true;
                   *jobId = pJob->id;

                   LOG_DEBUG_MESSAGE("Found launched session with jobId: " + pJob->id + " status: " + pJob->status);

                   streamJobStatus(pJob->id);
                }
             },
             [=](const Error& error)
             {
               if (error.getCode() == rstudio::job_launcher::client::errc::ObjectNotFound)
               {
                  LOG_DEBUG_MESSAGE("Launcher returns job not found for " + pContext->context().username + " session: " + pContext->sessionIdentifier());

                  // job has not yet been created - redirect back to the homepage to
                  // force the user to launch a new session
                  //
                  // we used to allow a job to be implicitly launched here, but we've seen
                  // a few instances in the wild where we get into a tight loop and peg the launcher
                  // to query for endpoints over and over, for multiple different requests - this is
                  // possible if for example there are a lot of requests being made from the front end
                  //
                  // each one of these requests can create several requests each, as each of them have to poll
                  // the launcher to get its available endpoints, which can create a request storm
                  // and prevent the system from functioning entirely
                  //
                  // another reason to avoid an implicit launch is depending on timing, it is possible
                  // that multiple jobs could be launched for the same session - while not disastrous
                  // this is wasteful at the very least
                  redirectToHomePage(pContext, true);
                  return;
               }
               else
               {
                  LOG_ERROR_MESSAGE("Error getting session job from launcher: " + error.asString());

                  // some other unexpected Job Launcher error has occurred
                  errorHandler(error);
               }
             });
         }
         else
         {
            LOG_ERROR_MESSAGE("Error getting session endpoints (after launch) - getting job state : " + error.getSummary());

            // ensure that the session job hasn't exited - if so, it is likely due to an invalid session scope
            Error error = job_launcher::launcherClient()->getJobState(*jobId, {}, pContext->context().username,
             [=](const rstudio::job_launcher::impls::JobPtr& pJob)
             {
                if (pJob->status == rstudio::job_launcher::impls::Job::Status::Finished)
                {
                   if (pJob->exitCode && handleInvalidSessionExit(pContext, pJob->exitCode.get()))
                      return;

                   // job finished but it was not a recoverable error
                   errorHandler(systemError(http::status::InternalServerError,
                                            "Unrecoverable session exit", ERROR_LOCATION));
                   return;
                }

                // continue polling for job's endpoints on exponential backoff timer
                bool keepTrying = pBackoff->next();
                if (!keepTrying)
                {
                   errorHandler(Error(server::errc::SessionUnavailableError, ERROR_LOCATION));
                   return;
                }

             }, errorHandler);

            if (error)
            {
               errorHandler(error);
               return;
            }
         }
      };

      // fetch the available endpoints for the session
      emitConnectionStatusInfo(pContext, "Determining session's network address");

      Error error = getLauncherSessionEndpoints(pContext->sessionIdentifier(),
                                                pContext->context().username,
                                                onSessionEndpoints,
                                                onSessionEndpointsError);
      if (error)
      {
         errorHandler(error);
         return;
      }
   };


   ExponentialBackoffPtr exponentialBackoff =
         boost::make_shared<ExponentialBackoff>(pContext->connection()->ioContext(),
                                                boost::posix_time::milliseconds(200),
                                                boost::posix_time::seconds(getServerIntOption(kLauncherSessionsProxyTimeoutSeconds, 25)),
                                                fetchEndpoints);

   exponentialBackoff->next();
}

void implicitlyProxyToLauncherSession(const boost::shared_ptr<AsyncConnectionContext>& pContext,
                                      const boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints>& pSessionEndpoints,
                                      const http::ErrorHandler& errorHandler)
{
   // proxy request to launcher session, implicitly launching a session if
   // it does not already exist as a job
   proxyToLauncherSession(pContext, pSessionEndpoints,
    [=](const Error& error)
    {
       rstudio::server::job_launcher::removeSessionCaches(pContext->sessionIdentifier(), pContext->context().username);

       // Check for errors related to the endpoint/session ssl caches being stale and retry if so.
       // This can happen when resuming a session in with load balancing enabled because we do not yet have cluster-wide
       // session start or exit events
       if (error.getCode() == boost::system::errc::connection_refused ||
           error.getCode() == boost::system::errc::timed_out ||
           error.getCode() == boost::system::errc::host_unreachable ||
           http::util::isSslCertificateVerifyFailedError(error))
       {
          LOG_DEBUG_MESSAGE("Error proxying request to cached launcher session - retrying: " + error.getSummary());

          // could not connect to the cached endpoint
          // involve the job launcher APIs and fetch the other available endpoints
          // and attempt to proxy to them
          proxyToLauncherSession(pContext, errorHandler);
       }
       else
       {
          LOG_DEBUG_MESSAGE("Error proxying request to cached launcher session: " + error.getSummary());

          // error indicates that we had successfully connected, but something went wrong
          // (like the connection was closed) - in this case, we don't want to reproxy the request
          // but instead invoke the original error handler
          errorHandler(error);
       }
    }, false);
}

void writeRpcError(const Error& error,
                   const boost::shared_ptr<http::AsyncConnection>& pConnection)
{
   json::JsonRpcResponse response;
   response.setError(error);

   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();
}

bool checkConnectionStatus(const boost::shared_ptr<http::AsyncConnection>& pConnection,
                           const std::string& clientInitId,
                           const std::string& msgId,
                           boost::shared_ptr<ConnectionStatus>& pStatus)
{
   bool hasReply = false;
   LOCK_MUTEX(s_mutex)
   {
      // get the current message (if any) for the associated client_init request
      auto iter = s_connectionStatusMessages.find(clientInitId);
      if (iter != s_connectionStatusMessages.end())
      {
         pStatus = iter->second;

         if (pStatus)
         {
            std::pair<std::string, std::string> connectionInfo = pStatus->message();
            if (msgId != connectionInfo.first)
                hasReply = true;
         }
         if (!hasReply)
         {
            // save this connection so that any future updates will notify the client
            // with the connection status updates
            s_connectionInfoConnections[clientInitId] = pConnection;
         }
      }
   }
   END_LOCK_MUTEX
   return hasReply;
}

void handleGetJobConnectionStatus(const boost::shared_ptr<const http::Request>& pRequest,
                                  const boost::shared_ptr<http::AsyncConnection>& pConnection,
                                  const std::string& sessionIdentifier,
                                  const std::string& username)
{
   json::JsonRpcRequest jsonRpcRequest;
   Error error = json::parseJsonRpcRequest(pRequest->body(), &jsonRpcRequest);
   if (error)
   {
      LOG_ERROR(error);
      writeRpcError(error, pConnection);
      return;
   }

   // params
   // clientInitId - unique ID of the client_init request the client wants connection info for
   // msgId - unique ID of message that we send to the client, and the client will send this
   // on subsequent requests so that we know whether or not to resend the current status message
   std::string clientInitId, msgId;
   if (jsonRpcRequest.params.getSize() >= 2)
   {
      error = json::readParams(jsonRpcRequest.params, &clientInitId, &msgId);
      if (error)
      {
         LOG_ERROR(error);
         writeRpcError(error, pConnection);
         return;
      }
   }

   boost::shared_ptr<ConnectionStatus> pStatus;
   // If there's no immediate reply, this also adds pConnection for clientInitId
   bool hasReply = checkConnectionStatus(pConnection, clientInitId, msgId, pStatus);

   // There's a client_init pending and it's already supplied a status
   if (hasReply)
   {
      writeConnectionStatusToConnection(clientInitId, pStatus, pConnection);
   }
   // If there's no client_init pending pConnection gets stored in a table by clientInitId
   else if (!pStatus)
   {
      writeRetryConnectionStatus(clientInitId, pConnection);

      LOG_DEBUG_MESSAGE("No client_init found - sending retry response: " + pRequest->debugInfo());
   }
   // else - there is a client init pending that will send the status and remove it when it's done
   else
      LOG_DEBUG_MESSAGE("getJobConnectionStatus - waiting for status of: " + sessionIdentifier + " clientInitId: " + clientInitId + " for user: " + username);
}

void proxyRequestToSession(boost::shared_ptr<AsyncConnectionContext> pContext,
                           const http::ErrorHandler& errorHandler)
{
   rstudio::job_launcher::client::SessionEndpoint sessionEndpoint;
   bool hasCachedEndpoint = job_launcher::getCachedSessionEndpoint(pContext->sessionIdentifier(), pContext->context().username, &sessionEndpoint);

   // For Ssl, if we've already populated the cert, skip fetching it again just in case our cached entry has already expired
   if (isSessionSslEnabled(pContext->context().scope.isVSCode()) && pContext->sessionSslCert().empty())
   {
      if (useSessionSslAutoCert())
      {
         SessionJobInfo jobInfo;
         std::string sessionId = pContext->sessionIdentifier();
         std::string username = pContext->context().username;
         if (!getCachedSessionJobInfo(sessionId, username, &jobInfo))
         {
            if (hasCachedEndpoint)
            {
               // The endpoint is cached, but not session info that has the session ssl cert. We used to always cache the session ssl cert before
               // getting the endpoints but now update the session ssl cert with the endpoints. Because they are
               // separate lru caches though, this is still a remote possibility.
               LOG_DEBUG_MESSAGE("Cached endpoint but no cached ssl cert");
               getLauncherSessionJobInfo(sessionId, username,
                     [=](const SessionJobInfo& jobInfo, const bool cachedJobInfo)
                     {
                        pContext->setSessionSslCert(jobInfo.sessionSslCert);

                        proxyRequestToSession(pContext, errorHandler);
                     },
                     [=](const core::Error& error)
                     {
                        Error lookupErr = error;
                        lookupErr.addProperty("description", "Error in job lookup for uncached sessionJobInfo for session: " + sessionId);
                        LOG_ERROR(lookupErr);

                        errorHandler(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
                     }, "proxying request: " + pContext->connection()->request().uri());

               return;
            }
         }
         else
         {
            pContext->setSessionSslCert(jobInfo.sessionSslCert);
         }
      }
      else
         pContext->setSessionSslCert(getSessionSslCertAuthority());
   }

   if (hasCachedEndpoint)
   {
      boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints> pSessionEndpoints(
               new rstudio::job_launcher::client::SessionEndpoints{sessionEndpoint});

      LOG_DEBUG_MESSAGE("Proxy to launcher session with cached endpoint: " + core::http::URL::formatAddress(sessionEndpoint.protocol, sessionEndpoint.host, sessionEndpoint.port) + "/" + pContext->request()->debugInfo());

      implicitlyProxyToLauncherSession(pContext, pSessionEndpoints, errorHandler);
   }
   else
   {
      proxyToLauncherSession(pContext, errorHandler);
   }
}

/*
 * Including all request patterns that are made on an idle session to avoid keeping the session alive when unattended.
 * Also including requests for static resources to avoid overhead of calling updateSessionLastActiveTime redundantly during the initial load.
 */
const std::string s_jupyterIdleRequestPatterns[] = { "/workbench-jupyterlab/heartbeat", "/api/kernels", "/api/sessions",
                                                     "/api/terminals", "/api/kernelspecs", "/api/contents", "/static/",
                                                     "/server-proxy/servers-info"};

bool shouldRefreshJupyterCredentials(const std::string& uri)
{
   for (const std::string& pattern : s_jupyterIdleRequestPatterns)
      if (uri.find(pattern) != std::string::npos)
         return false;

   return true;
}

/*
 * Ideally the websocket traffic msgs could be decoded to detect active versus idle, heartbeat style messages.
 * For now, all requests made to the vscode except for these static ones will create
 * the session and update the last active time (rate limited). Any websocket messages, will keep the
 * session alive once the session has been created but they do not update the last
 * active time itself.
 *
 * Excluding all of the static resources just to avoid updateSessionLastActiveTime overhead for
 * these requests that come in bursts and do not need a UserSession.
 */
const std::string s_vscodeIdleRequestPatterns[] = { "/static/", "/vscode-remote-resource" };

bool shouldRefreshVSCodeCredentials(const std::string& uri)
{
   for (const std::string& pattern : s_vscodeIdleRequestPatterns)
      if (uri.find(pattern) != std::string::npos)
         return false;

   return true;
}


} // anonymous namespace

std::string getJobSessionSslCert(const rstudio::job_launcher::impls::JobPtr pJob,
                                   const std::string sessionIdentifier,
                                   const std::string username)
{
   std::string sslCert = rstudio::job_launcher::client::getJobEnvVar(pJob, kSessionSslCertEnvVar);
   if (sslCert.empty())
   {
      LOG_WARNING_MESSAGE("Ssl cert for session: " + sessionIdentifier + " not found for job");
   }
   return sslCert;
}

std::string convertToShortSessionId(const std::string& sessionId)
{
   if (sessionId.size() > 8)
       return sessionId.substr(sessionId.size() - 8);
   return sessionId;
}

std::string getSessionCacheKey(const std::string& longOrShortSessionId, const std::string& username)
{
   // In proxy requests we have the long form, but for session rpc requests we only have the short form
   std::string shortSessionId = convertToShortSessionId(longOrShortSessionId);

   return shortSessionId + "." + username;
}

void getLauncherSessionJobInfo(const std::string& sessionId,
                               const std::string& username,
                               const SessionJobInfoHandler& onSessionJobInfo,
                               const http::ErrorHandler& onSessionJobInfoError,
                               const std::string& reason)
{
   std::string key = getSessionCacheKey(sessionId, username);

   SessionJobInfo jobInfo;
   if (s_sessionJobInfoCache.get(key, &jobInfo))
   {
      // determine if it's possible the cache is stale - i.e. a session was suspended and resumed which will take some time.
      // this let's us trust recent cache entries to avoid looping retries when there's an error connecting unrelated to the cache
      boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
      boost::posix_time::time_duration cacheDuration(boost::posix_time::microsec_clock::universal_time() - jobInfo.cacheTime);
      bool maybeStale = now > jobInfo.cacheTime && cacheDuration > boost::posix_time::seconds(10);
      onSessionJobInfo(jobInfo, maybeStale);
      return;
   }

   bool needsRequest;
   // Create an object to track this request so we can batch calls for the same session
   boost::shared_ptr<JobInfoRequest> jobInfoRequest = createJobInfoRequest(key, onSessionJobInfo,
                                                                           onSessionJobInfoError, reason, &needsRequest);
   if (!needsRequest)
   {
      LOG_DEBUG_MESSAGE("Queuing job info request for: " + username + ":" + sessionId + " - reason:" + reason);
      return;
   }

   auto fetchSessionJobInfo = [=](ExponentialBackoffPtr pBackoff)
   {

      auto onSessionEndpoints = [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints,
                                    const rstudio::job_launcher::impls::JobPtr& pJob)
      {
         SessionJobInfo jobInfo;

         jobInfo.endpoints = endpoints;
         if (isSessionSslEnabled(pJob->hasTag(kLauncherVSCodeSessionTag)))
         {
            // It's awkward to figure out the HTTPs status from the output for vscode/jupyter and for rsessions,
            // if ssl is enabled, we should connect with ssl even if we could not parse the output
            for (rstudio::job_launcher::client::SessionEndpoint& endpoint: jobInfo.endpoints)
               endpoint.protocol = "https";

            // If we configured this job with an auto sessionSsl cert, update the cache when we get the new endpoints.
            // Although the certs are cached when the job is created, we might have started the job from another
            // server in the cluster. This ensures we don't use stale cached session ssl certs.
            if (useSessionSslAutoCert())
            {
               jobInfo.sessionSslCert = getJobSessionSslCert(pJob, sessionId, username);
               if (jobInfo.sessionSslCert.empty())
               {
                  sendJobInfoErrorResponse(key, jobInfoRequest, sessionId, username,
                                           systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
                  return;
               }
            }
         }
         jobInfo.editor = job_launcher::getEditorFromJob(pJob);
         jobInfo.submissionTime = pJob->submissionTime;
         sendJobInfoSuccessResponse(key, jobInfoRequest, sessionId, username, jobInfo);
      };

      Error error = getLauncherSessionEndpoints(
               sessionId,
               username,
               onSessionEndpoints,
               [=](const core::Error& error) {
                  if (error.getCode() == rstudio::job_launcher::client::errc::ObjectNotFound)
                  {
                     if (pBackoff->next())
                     {
                        LOG_DEBUG_MESSAGE("Retrying getLauncherSessionJobInfo: " + key + " - job not found:" + reason);
                        return;
                     }
                  }
                  else if (error.getCode() == rstudio::job_launcher::client::errc::JobFinished)
                     LOG_DEBUG_MESSAGE("Job finished before ip-address and port were found: " + key + " for: " + reason);
                  sendJobInfoErrorResponse(key, jobInfoRequest, sessionId, username, error);
               });

       if (error)
          sendJobInfoErrorResponse(key, jobInfoRequest, sessionId, username, error);
   };

   LOG_DEBUG_MESSAGE("Request to getLauncherSessionJobInfo: " + reason);

   // Retry 5 times, waiting for > 5 secs. When load balancing, once in a long while jobs started on launcher node 1 may
   // not show up for ~5 secs on node 2 so this will eliminate errors in that case, adding a little delay when there really
   // is no job.
   ExponentialBackoffPtr exponentialBackoff =
         boost::make_shared<ExponentialBackoff>(server::server()->ioContext(),
                                                boost::posix_time::milliseconds(500),
                                                boost::posix_time::seconds(getServerIntOption(kLauncherSessionsProxyTimeoutSeconds, 25)),
                                                fetchSessionJobInfo);

   exponentialBackoff->next();
}

Error getLauncherSessionEndpoints(const std::string& sessionId,
                                  const std::string& username,
                                  const rstudio::job_launcher::client::GetSessionEndpointsCompletionHandler& onSessionEndpoints,
                                  const http::ErrorHandler& onSessionEndpointsError)
{
   return job_launcher::launcherClient()->getSessionEndpoints(
            sessionId,
            kContainerSessionDefaultPort,
            username,
            getPortRegexForJob,
            onSessionEndpoints,
            onSessionEndpointsError,
            true);
}

Error allocateNewSessionUrl(const std::string& username,
                            const std::string& workbench,
                            const std::string& inputProjectId,
                            const std::string& workingDir,
                            const json::Object& launchParams,
                            const std::string& label,
                            const std::string& hostPageUrl,
                            std::string* pNewSessionId,
                            std::string* pNewProjectId,
                            std::string* pNewSessionUrl)
{
   system::User user;
   Error userError = system::getUserFromUsername(username, user);
   if (userError)
      return userError;

   std::string projectId = inputProjectId;

   std::string newSessionId = storage::allocateSessionId();
   if (projectId.empty() && !workingDir.empty())
      projectId = storage::getProjectIdForPath(workingDir, user);

   std::string newSessionProjectId = projectId;
   // Take off the user id (5 chars) as they get added below
   if (newSessionProjectId.size() > 8)
       newSessionProjectId = newSessionProjectId.substr(newSessionProjectId.size() - 8);

   // Note: Not adding the VS Code folder query params here because it seems like this URL is not used but maybe it should be here for consistency...
   std::string newSessionUrl = r_util::getSessionUrlForScope(r_util::getSessionScope(workbench, newSessionId, newSessionProjectId, user.getUserId()), hostPageUrl);


   size_t numAffectedRows = 0;
   Error error = storage::recordSessionLaunch(newSessionId, user.getUserId(), username, workbench, newSessionProjectId,
                                              FilePath(workingDir), label, launchParams, &numAffectedRows);
   if (error)
      return error;

   if (numAffectedRows == 0)
      return systemError(boost::system::errc::operation_canceled, "Unable to record session launch: " + newSessionId, ERROR_LOCATION);

   *pNewSessionId = newSessionId;
   *pNewProjectId = newSessionProjectId;
   *pNewSessionUrl = newSessionUrl;

   return Success();
}

void handleWorkspacesNewSessionUrlRequest(const boost::shared_ptr<http::AsyncConnection>& pConnection, const std::string& username)
{
   json::Value body;

   LOG_DEBUG_MESSAGE("- Start workspaces new session url: " + pConnection->request().debugInfo());

   // get the host page url
   std::string hostPageUrl = pConnection->request().headerValue("referer");

   // default to creating a new empty session in the home directory
   std::string projectId;
   std::string workingDir("~");
   std::string workbench(kWorkbenchRStudio);
   std::string path, name, workspace;
   json::Value launchParamsVal;

   // read session creation parameters if present
   json::Value params;
   if (!params.parse(pConnection->request().body()) && params.isObject())
   {
      // we'll use defaults if empty, but if parameters are present, enforce that they're what we
      // expect
      const json::Object& paramObj = params.getObject();
      Error error = json::readObject(paramObj, "working_directory", workingDir);

      if (!error)
         error = json::getOptionalParam(paramObj, "project_id", std::string(), &projectId);
      if (error)
      {
         pConnection->response().setError(error);
         pConnection->writeResponse();
         return;
      }

      // read launch parameters if present
      auto it = paramObj.find("launch_parameters");
      if (it != paramObj.end())
      {
         launchParamsVal = (*it).getValue();
      }

      // determine workbench type (defaulting to R session)
      it = paramObj.find("workbench");
      if (it != paramObj.end())
      {
         workbench = (*it).getValue().getString();
      }

      error = json::getOptionalParam(paramObj, "path", std::string(), &path);
      if (error)
      {
         pConnection->response().setError(error);
         pConnection->writeResponse();
         return;
      }

      error = json::getOptionalParam(paramObj, "name", std::string(), &name);
      if (error)
      {
         pConnection->response().setError(error);
         pConnection->writeResponse();
         return;
      }
      bool use_prefix;
      error = json::getOptionalParam(paramObj, "use_prefix", true, &use_prefix);
      if (error)
      {
         pConnection->response().setError(error);
         pConnection->writeResponse();
         return;
      }
      if (!use_prefix) // Ignore the referer header when this comes from the api
         hostPageUrl = std::string();

      error = json::getOptionalParam(paramObj, "workspace", std::string(), &workspace);
      if (error)
      {
         pConnection->response().setError(error);
         pConnection->writeResponse();
         return;
      }
   }

   std::string newSessionId, newSessionProjectId, newSessionUrl;

   std::string label = workbench + " Session";

   json::Object launchParams;
   if (launchParamsVal.isObject())
   {
      launchParams = launchParamsVal.getObject();
      Error error = json::getOptionalParam(launchParams, "name", label, &label);
      if (error)
         LOG_DEBUG_MESSAGE("Error getting name from launch params");
   }

   Error error = allocateNewSessionUrl(username, workbench, projectId, workingDir, launchParams, label, hostPageUrl, &newSessionId, &newSessionProjectId, &newSessionUrl);
   if (error)
   {
      pConnection->response().setError(error);
      pConnection->writeResponse();
      return;
   }

   // append any query parameters to the URL
   if (pConnection->request().queryParams().size() > 0)
   {
      std::string queryString;
      http::util::buildQueryString(pConnection->request().queryParams(), &queryString);
      newSessionUrl += "?" + queryString;
   }

   // create result object
   json::Object result;
   result["url"] = newSessionUrl;
   result["id"] = newSessionId;
   result["project_id"] = newSessionProjectId;

   // return the new URL and ID
   pConnection->response().setNoCacheHeaders();
   pConnection->response().setContentType("application/json");
   std::stringstream str;
   result.write(str);
   pConnection->response().setBody(str);

   LOG_DEBUG_MESSAGE("-- Response for new session url: " + newSessionUrl + " for: " + pConnection->request().debugInfoFinal());

   pConnection->writeResponse();
}

void sendStopSessions(const core::http::Request& request, const std::string& username,
                      const std::vector<std::string>& sessionsToShutdown, bool killSession, bool useAbort)
{
   std::string cookieHeader = request.headerValue("Cookie");
   std::string csrfToken = request.cookieValue(kCSRFTokenCookie);

   // copy the request over to a new shared_ptr so we can capture it
   boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
   pRequest->assign(request);

   // Error trying to stop or abort a session - log the error as we have already responded
   http::ErrorHandler onSessionRequestError = [=](const core::Error& error)
   {
      LOG_DEBUG_MESSAGE("Request to stop session failed: " + error.asString());
      LOG_ERROR(error);
   };

   auto onAbortComplete = [](const http::Response &response)
   {
      LOG_DEBUG_MESSAGE("Abort session complete with response status: " + response.statusCode());
   };

   for (auto sessionId : sessionsToShutdown)
   {
      auto onJobComplete = [=]()
      {
         LOG_DEBUG_MESSAGE("Shutdown sessions for: " + username + ":" + sessionId + " successful");
      };

      http::ErrorHandler onGetJobError = [=](const core::Error& error)
      {
         // Job does not exist - clear the active_session_metadata record and return success
         if (error.getCode() == rstudio::job_launcher::client::errc::ObjectNotFound)
         {
            size_t removedCount = 0;
            Error dbError = storage::deleteActiveSessionRecord(sessionId, &removedCount);
            if (!dbError)
            {
               if (removedCount == 0)
                  LOG_DEBUG_MESSAGE("Failed to remove session record with no job for: " + username + ":" + sessionId);
               else
                  LOG_DEBUG_MESSAGE("Removed session record with no job for: " + username + ":" + sessionId);
            }
            else
            {
               dbError.addProperty("description", "DB error deleting sesson record for: " + sessionId + ":" + username);
               LOG_ERROR(dbError);
            }
         }
         else
         {
            Error resError = error;
            resError.addProperty("description", "Error looking up job for stop session: " + sessionId + ":" + username);

            // Error trying to find the job to stop - respond with an error back to the browser.
            LOG_ERROR(resError);
         }
      };

      // get the job for the session
      Error error = job_launcher::launcherClient()->getSessionJob(
         sessionId,
         username,
         true,
         false,
         [=](const rstudio::job_launcher::impls::JobPtr& pJob)
         {
            using namespace rstudio::job_launcher;

            if (!rstudio::job_launcher::impls::Job::Status::isTerminal(pJob->status))
               job_launcher::rpc::markSessionAsShuttingDown(sessionId, username);

            // Jobs that haven't started yet we cancel, while those that have get
            // a SIGKILL equivalent (if requested).
            bool jobRunning = (pJob->status == impls::Job::Status::Running);
            if (!jobRunning || killSession)
            {
               LOG_DEBUG_MESSAGE("Terminating job: " + pJob->id + " for: " + pRequest->debugInfo());

               job_launcher::launcherClient()->commandJob(pJob->id,
                                             username,
                                             jobRunning
                                                 ? client::JobOperationKill
                                                 : client::JobOperationCancel,
                                             onJobComplete,
                                             onSessionRequestError);
               return;
            }

            // Otherwise we gracefully shut down the session. For RStudio Pro this
            // means sending an "abort" RPC call; for others we use a SIGTERM
            // equivalent.
            if (!pJob->hasTag(kLauncherJupyterSessionTag) &&
                !pJob->hasTag(kLauncherVSCodeSessionTag) &&
                !pJob->hasTag(kLauncherPositronSessionTag))
            {
               if (!useAbort)
               {
                  // send quit_session RPC for clean session stop
                  core::json::Array params;
                  params.push_back(json::Value(false));
                  params.push_back(json::Value(""));
                  params.push_back(json::Value(""));
                  params.push_back(json::Value(""));

                  job_launcher::sendRpcToSession(username, sessionId, cookieHeader, csrfToken, "quit_session", params, onAbortComplete, onSessionRequestError);
               }
               else
               {
                  // the /rpc/abort does not do csrf checking so works from the api
                  core::json::Array params;
                  params.push_back(json::Value(sessionId));
                  params.push_back(json::Value(username));

                  job_launcher::sendRpcToSession(username, sessionId, cookieHeader, csrfToken, "abort", params, onAbortComplete, onSessionRequestError);
               }
            }
            else
            {
               LOG_DEBUG_MESSAGE("Sending stop to job launcher for job: " + pJob->id + " for: " + pRequest->debugInfo());

               job_launcher::launcherClient()->commandJob(pJob->id,
                                             username,
                                             client::JobOperationStop,
                                             onJobComplete,
                                             onSessionRequestError);
            }
         }, onGetJobError);
   }
}

void sendSuspendSessions(const core::http::Request& request, const std::string& username,
                         const std::vector<std::string>& sessionsToSuspend)
{
   std::string cookieHeader = request.headerValue("Cookie");
   std::string csrfToken = request.cookieValue(kCSRFTokenCookie);

   // copy the request over to a new shared_ptr so we can capture it
   boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
   pRequest->assign(request);

   auto onSuspendComplete = [](const http::Response &response)
   {
      LOG_DEBUG_MESSAGE("Suspend session complete with response status: " + response.statusCode());
   };

   http::ErrorHandler onSessionRequestError = [=](const core::Error& error)
   {
      LOG_DEBUG_MESSAGE("Request to suspend session failed: " + error.asString());
      LOG_ERROR(error);
   };


   for (auto sessionId : sessionsToSuspend)
   {
       // update activity_state in the database before telling the session since it will update it to 'saved' via rpc once it has finishing saving the data
       storage::recordSessionSuspending(sessionId, username);

       core::json::Array params;
       params.push_back(json::Value(true));

       job_launcher::sendRpcToSession(username, sessionId, cookieHeader, csrfToken, "suspend_session", params, onSuspendComplete, onSessionRequestError);
   }

   // notify homepage
   api::handleUserJobStatusEvent(username);
}

void handleWorkspacesShutdownSessionsRequest(const boost::shared_ptr<http::AsyncConnection>& pConnection, const std::string& username, bool killSession)
{
   json::Value body;

   const core::http::Request& request = pConnection->request();
   core::http::Response& response = pConnection->response();

   if (request.queryParams().size() <= 0)
   {
      // if there are no sessions to be shutdown, return an error
      response.setError(http::status::BadRequest, "No sessions specified");
      pConnection->writeResponse();
      return;
   }

   // get the sessions to shutdown
   std::string sessionIds = request.queryParamValue("sessionIds");

   // build a vector of session ids to shutdown
   std::vector<std::string> sessionsToShutdown;
   boost::split(sessionsToShutdown, sessionIds, boost::is_any_of(","));

   LOG_DEBUG_MESSAGE("Handling workspaces shutdown_sessions: " + sessionIds + " for: " + request.debugInfo());

   sendStopSessions(request, username, sessionsToShutdown, killSession, false /* use quit_session here because we have the csrf token */);

   response.setStatusCode(http::status::Ok);
   pConnection->writeResponse();
}

void handleWorkspacesSuspendSessionsRequest(const boost::shared_ptr<http::AsyncConnection>& pConnection, const std::string& username)
{
   json::Value body;

   const core::http::Request& request = pConnection->request();
   core::http::Response& response = pConnection->response();

   std::string cookieHeader = request.headerValue("Cookie");
   std::string csrfToken = request.cookieValue(kCSRFTokenCookie);

   std::string sessionIds = request.queryParamValue("sessionIds");
   if (sessionIds.empty())
   {
      // if there are no sessions to be suspended - return an error
      response.setError(http::status::BadRequest, "No sessions specified");
      pConnection->writeResponse();
      return;
   }

   std::vector<std::string> sessionsToSuspend;
   boost::split(sessionsToSuspend, sessionIds, boost::is_any_of(","));

   LOG_DEBUG_MESSAGE("Handling workspaces suspend_sessions: " + sessionIds + " for: " + request.debugInfo());

   sendSuspendSessions(request, username, sessionsToSuspend);

   response.setStatusCode(http::status::Ok);
   pConnection->writeResponse();
}

Error beginSessionResume(const std::string& username, const std::string& sessionId, const std::string& hostPageUrl,
                         const json::Object& launchParams, std::string* pProjectId, std::string* pSessionUrl)
{
   core::system::User user;
   Error userError = system::getUserFromUsername(username, user);
   if (userError)
      return userError;

   storage::ActiveSessionRecord activeSessionRecord;
   Error error = storage::getActiveSessionRecord(sessionId, &activeSessionRecord);
   if (error)
      return error;

   if (activeSessionRecord.workbench_ != kWorkbenchRStudio)
      return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

   error = storage::recordSessionResuming(username, sessionId, launchParams.write());
   if (error)
      return error;

   // notify the homepage
   api::handleUserJobStatusEvent(username);

   // In the DB the project column stores the projectId
   *pProjectId = activeSessionRecord.project_.has_value() ? activeSessionRecord.project_.get() : kProjectNoneId;

   *pSessionUrl = r_util::getSessionUrlForScope(r_util::getSessionScope(kWorkbenchRStudio, sessionId, *pProjectId, user.getUserId()), hostPageUrl);

   return Success();
}

void handleUpdateLaunchParams(const boost::shared_ptr<http::AsyncConnection>& pConnection, const std::string& username)
{
   const core::http::Request& request = pConnection->request();
   core::http::Response& response = pConnection->response();

   core::system::User user;
   Error userError = system::getUserFromUsername(username, user);
   if (userError)
   {
      response.setError(userError);
      pConnection->writeResponse();
      return;
   }

   std::string hostPageUrl = request.headerValue("referer");

   json::Value params;
   Error error = params.parse(request.body());
   if (error)
   {
      LOG_ERROR(error);
      response.setError(error);
      pConnection->writeResponse();
      return;
   }
   if (!params.isObject())
   {
      Error error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);
      LOG_ERROR(error);
      response.setError(error);
      pConnection->writeResponse();
      return;
   }

   std::string sessionId;
   json::Object launchParams;
   error = json::readObject(params.getObject(),
            "session_id", sessionId,
            "launch_parameters", launchParams);
   if (error)
   {
      LOG_ERROR(error);
      response.setError(error);
      pConnection->writeResponse();
      return;
   }

   // For api clients, responding with the url and project_id. The homepage stores these and doesn't look
   // at the response but since you need at least the url to join, might as well return it here in case it
   // has changed, and to keep users from having to keep it.
   json::Object result;
   std::string projectId, sessionUrl;

   error = beginSessionResume(username, sessionId, hostPageUrl, launchParams, &projectId, &sessionUrl);
   if (error)
   {
      LOG_ERROR(error);
      response.setError(error);
      pConnection->writeResponse();
      return;
   }

   result["url"] = sessionUrl;
   result["project_id"] = projectId;

   // return the new URL and ID
   response.setNoCacheHeaders();
   response.setContentType("application/json");
   std::stringstream str;
   result.write(str);
   response.setBody(str);
   response.setStatusCode(http::status::Ok);
   pConnection->writeResponse();
}

void handleCloseProject(const boost::shared_ptr<http::AsyncConnection>& pConnection, const std::string& username)
{
   core::system::User user;
   Error userError = system::getUserFromUsername(username, user);
   if (userError)
   {
      pConnection->response().setError(userError);
      pConnection->writeResponse();
      return;
   }

   const core::http::Request& request = pConnection->request();
   core::http::Response& response = pConnection->response();

   std::string projectIdStr = request.queryParamValue("projectId");
   if (projectIdStr.empty())
   {
      response.setError(http::status::BadRequest, "No projectId specified");
      pConnection->writeResponse();
      return;
   }

   core::r_util::ProjectId projectId(projectIdStr, user.getUserId());

   core::Error error = storage::updateProjectClosedState(username, projectId.asString(), true);

   if (error)
   {
      response.setError(error);
   }
   else
   {
      response.setStatusCode(http::status::Ok);
      // this triggers a refresh of a pending workspaces/model request so we see the project go away right away
      api::handleUserJobStatusEvent(username);
   }

   pConnection->writeResponse();
}

// An request handler handles homepage requests from rserver instead of rworkspaces. Returns true if it handles
// the request, false if it should go to rworkspaces.
bool handleWorkspacesRequest(const boost::shared_ptr<const http::Request>& pRequest,
                             const boost::shared_ptr<http::AsyncConnection>& pConnection,
                             const std::string& username)
{
   auto neo = boost::algorithm::starts_with(pRequest->virtualPath(), "/s");
   std::string uri = pRequest->uri();
   std::size_t pos = uri.find("?");
   if (pos != std::string::npos)
      uri.erase(pos);
   const char * const kIndexFile = neo ? "index.html" :  "index.htm";
   if (uri == kWorkspacesHome)
      uri += kIndexFile;

   core::FilePath wwwPath = getServerPathOption(kWorkspacesWwwPath);

   auto filepath = neo ? wwwPath.completePath("../homepage/dist") : wwwPath;

   std::string mainPagePath = std::string(kWorkspacesHome);
   std::string mainPage = mainPagePath + kIndexFile;

   if (uri.find(kWorkspacesHomeModel) != std::string::npos)
   {
      api::handleWorkspacesModelRequest(pConnection, username);
      return true;
   }
   else if (uri == kWorkspacesHomeNewSessionUrl)
   {
      handleWorkspacesNewSessionUrlRequest(pConnection, username);
      return true;
   }
   else if (uri == kWorkspacesHomeShutdownSessions)
   {
      handleWorkspacesShutdownSessionsRequest(pConnection, username, false);
      return true;
   }
   else if (uri == kWorkspacesHomeKillSessions)
   {
      handleWorkspacesShutdownSessionsRequest(pConnection, username, true);
      return true;
   }
   else if (uri == kWorkspacesHomeSuspendSessions)
   {
      handleWorkspacesSuspendSessionsRequest(pConnection, username);
      return true;
   }
   else if (uri == kWorkspacesHomeCloseProject)
   {
      handleCloseProject(pConnection, username);
      return true;
   }
   else if (uri == kWorkspacesHomeUpdateLaunchParams)
   {
      handleUpdateLaunchParams(pConnection, username);
   }
   else if (uri == kWorkspacesPath) // Handle /workspaces by redirecting to to the main page url
   {
      r_util::SessionScope scope = session::workspaces::workspacesSessionScope();
      std::string urlPath = r_util::urlPathForSessionScope(scope);
      urlPath += mainPagePath.substr(1); // remove duplicate /

      LOG_DEBUG_MESSAGE("Workspaces server handler redirecting to the home page: " + urlPath);

      // Note the urlPath won't include the /s/<id> - the session context - but it will get added in the sessionContextResponseFilter
      pConnection->response().setMovedTemporarily(pConnection->request(), urlPath);
      pConnection->writeResponse();
   }
   else if (uri == mainPage || uri == (kWorkspacesHome "debug.htm") || uri == mainPagePath)
   {
      // this is the main page, so run it through a filter
      std::map<std::string, std::string> vars;

      // read existing CSRF token
      std::string csrfToken = core::http::getCSRFTokenCookie(*pRequest);
      vars["csrf_token"] = string_utils::htmlEscape(csrfToken, true /* isAttribute */);
      vars["csrf_token_meta"] = kCSRFTokenCookie;

      // pass admin legacy homepage setting to client
      vars["admin_use_legacy_homepage"] = getServerBoolOption(kServerUseLegacyHomepage) ? "true" : "false";

      // disable caching so the CSRF token isn't cached
      pConnection->response().setNoCacheHeaders();

      // return the index page with the token
      pConnection->response().setFile(filepath.completePath(
            uri.substr(uri.rfind('/') + 1)),
            *pRequest, text::TemplateFilter(vars));

      if (pConnection->response().contentType() == "text/html")
      {
         // add additional headers for HTML files (defend against clickjacking)
         pConnection->response().setFrameOptionHeaders(options().wwwFrameOrigin());
      }
      pConnection->writeResponse();
      return true;
   }
   else if (boost::algorithm::starts_with(uri, kWorkspacesPath))
   {
      // These should be handled by nginx but for compatibility...
      LOG_DEBUG_MESSAGE("Handling workspaces file request in rserver: " + pRequest->debugInfo());

      http::util::fileRequestHandler(
                     filepath.getAbsolutePath(),
                     kWorkspacesHome,
                     *pRequest, &(pConnection->response()));
      return true;
   }
   else
      LOG_DEBUG_MESSAGE("Starting rworkspaces with file storage disabled to handle request: " + pRequest->debugInfo());

   // go and start rworkspaces to handle the request
   return false;
}

bool proxyRequest(
      int requestType,
      const boost::shared_ptr<http::Request>& pRequest,
      const r_util::SessionContext& context,
      boost::shared_ptr<http::AsyncConnection> ptrConnection,
      const http::ErrorHandler& errorHandler,
      const ClientHandler& clientHandler)
{
   bool isWorkspaces = context.scope.isWorkspaces();

   // If we are not using rworkspaces, handle workspaces requests here
   if (isWorkspaces && !options().sessionUseFileStorage())
   {
      if (handleWorkspacesRequest(pRequest, ptrConnection, context.username))
         return true;
   }

   if (!job_launcher::launcherSessionsEnabled() || isWorkspaces)
   {
      // not proxying the request in the overlay for legacy sessions or when using rworkspaces
      return false;
   }

   // launching/routing sessions remotely through the Job Launcher
   boost::shared_ptr<AsyncConnectionContext> pContext =
         boost::make_shared<AsyncConnectionContext>(requestType, pRequest, context, ptrConnection, clientHandler);

   if (boost::algorithm::ends_with(pRequest->uri(), kGetJobConnectionStatus))
   {
      handleGetJobConnectionStatus(pRequest, ptrConnection, pContext->sessionIdentifier(), context.username);
      return true;
   }

   proxyRequestToSession(pContext, errorHandler);

   // overlay has proxied the request
   return true;
}

boost::regex getProxyPortRegex(const rstudio::job_launcher::impls::JobPtr& job)
{
   return s_proxyPortRegex;
}

Error getSessionProxyPort(
      const std::string& sessionId,
      const std::string& username,
      const boost::function<void(bool, const std::string&)>& onComplete,
      const http::ErrorHandler& errorHandler)
{
   std::string key = getSessionCacheKey(sessionId, username);

   // first check to see if the proxy port is in the cache
   std::string proxyPort;
   if (s_sessionProxyPortCache.get(key, &proxyPort))
   {
      onComplete(true, proxyPort);
      return Success();
   }

   // not in the cache - fetch it from the job launcher
   return job_launcher::launcherClient()->getSessionJob(sessionId, username, false, false,
   [=](const rstudio::job_launcher::impls::JobPtr& pJob)
   {
      bool isContainerized = (pJob->container && !pJob->container.get().image.empty());

      if (isContainerized)
      {
         LOG_DEBUG_MESSAGE("Getting session endpoints to find session proxy port for: " + username + ":" + sessionId);
         Error error = job_launcher::launcherClient()->getSessionEndpoints(
          sessionId, kSessionProxyDefaultPort, username, getProxyPortRegex,
          [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints,
              const rstudio::job_launcher::impls::JobPtr& pEndpointsJob)
          {
             if (endpoints.size() == 0)
             {
                LOG_ERROR_MESSAGE("No exposed port for container session proxy");
                errorHandler(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
                return;
             }

             const std::string& exposedPort = endpoints.front().port;
             s_sessionProxyPortCache.insert(key, exposedPort);

             onComplete(false, exposedPort);

          }, errorHandler);
      }
      else
      {
         boost::shared_ptr<std::string> pOutput(new std::string());

         Error error = job_launcher::launcherClient()->getJobOutput(pJob->id, username,
          [=](const json::Object& outputJson)
          {
             std::string output;
             Error error = json::readObject(outputJson, "output", output);
             if (error)
             {
                LOG_ERROR_MESSAGE("Could not parse output json from job output stream: " +
                                  outputJson.write());
                LOG_ERROR(error);

                errorHandler(systemError(boost::system::errc::protocol_error, ERROR_LOCATION));
                return false;
             }

             (*pOutput) += output;

             boost::smatch matches;
             if (boost::regex_search(*pOutput, matches, s_proxyPortRegex))
             {
                std::string port = matches[1];
                s_sessionProxyPortCache.insert(key, port);

                onComplete(false, port);
                return false;
             }

             // keep stream going until we get the bind location of the session proxy
             return true;
          }, errorHandler);

         if (error)
         {
            errorHandler(error);
            return;
         }
      }

   }, errorHandler);
}

void removePrefixFromRequestUri(const std::string& prefix, boost::shared_ptr<http::Request> pRequest)
{
   std::string uri = pRequest->uri();
   boost::erase_first(uri, prefix);
   pRequest->setUri(uri.empty() ? "/" : uri);
}


int detransformPort(const boost::shared_ptr<AsyncConnectionContext> pContext,
                    const std::string& securePort,
                    std::string* pPortToken,
                    boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // decode the port
   bool server;
   int port = server_core::detransformPort(*pPortToken, securePort, server);

   // another scenario that shouldn't happen, but if we couldn't decode the port and haven't tried the default token yet, try again with that
   if (port < 0 && *pPortToken != kDefaultPortToken)
      port = server_core::detransformPort(kDefaultPortToken, securePort, server);

   if (port < 0)
   {
      LOG_ERROR_MESSAGE("Could not decode obscured port.");
      ptrConnection->response().setStatusCode(http::status::NotFound);
      ptrConnection->writeResponse();
   }

   return port;
}

void retrievePortTokenFromJob(const std::string& username,
                              const std::string& sessionId,
                              const rstudio::job_launcher::impls::JobPtr& pJob,
                              std::string* pPortToken)
{
   // retrieve token from the Job's environment variable
   auto it = std::find_if(pJob->environment.begin(), pJob->environment.end(),
                          [](const std::pair<std::string, std::string>& value)
                          {
                             return value.first == kPortTokenEnvVar;
                          });

   // there shouldn't be a scenario where we can't locate the token in the session's
   // environment, but if so we try using the default token
   if (it == pJob->environment.end())
      LOG_WARNING_MESSAGE("Could not find the environment port token for user " + username +
                          " session " + sessionId);
   *pPortToken = it == pJob->environment.end() ? kDefaultPortToken : it->second;
}

void addPortTokenCookie(const std::string& portToken,
                        const boost::shared_ptr<AsyncConnectionContext>& pContext)
{
   std::string path = pContext->request()->proxiedUri();
   LOG_DEBUG_MESSAGE("In addPortTokenCookie with path:  "+ path + " and uri: " + pContext->request()->uri());
   boost::algorithm::replace_all(path, pContext->request()->uri(), "");
   http::URL completePath(path);

   LOG_DEBUG_MESSAGE("Adding port token cookie with path: " + path);

   bool isSecure = options().authCookiesForceSecure() ||
                   options().getOverlayOption("ssl-enabled") == "1" ||
                   pContext->request()->isSecure();

   http::Cookie cookie(*pContext->request(),
                       kPortTokenCookie,
                       portToken,
                       completePath.path(),
                       options().wwwSameSite(),
                       true, // HTTP only
                       isSecure);
   pContext->connection()->response().addCookie(cookie);
}

bool rejectExposedPortRequest(const boost::shared_ptr<http::Request> pRequest,
                              boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // code-server accepts proxying to /proxy/<port> and /absproxy/<port>
   // Jupyter with Jupyter Server Proxy installed accepts proxying to /proxy/<port>
   // We disable any predictable proxied URLs
   boost::smatch match;
   boost::regex re("(.*/s/[^/]+)?/(abs)?proxy/([0-9]+)([/?].*|$)");
   if (regex_utils::match(pRequest->uri(), match, re))
   {
      LOG_WARNING_MESSAGE("Returning NotFound error for exposed port proxy request: " + pRequest->uri());
      ptrConnection->response().setStatusCode(http::status::NotFound);
      ptrConnection->writeResponse();
      return true;
   }

   return false;
}

bool redirectVSCodeToLastOpened(const boost::shared_ptr<http::Request> pRequest,
                          const r_util::SessionContext& context,
                          const boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   if (pRequest->uri() == "/")
   {
      std::string lastOpenedFolder;
      Error error = vscode::getSessionFolder(context.scope.sessionId(), &lastOpenedFolder);
      if (error)
      {
         LOG_WARNING_MESSAGE("Failed to get last opened folder for session " + context.scope.id() +
         + "for user " + context.username + ": " + error.getMessage());
      }
      else if (!lastOpenedFolder.empty())
      {
         ptrConnection->response().setMovedTemporarily(*pRequest, lastOpenedFolder);
         ptrConnection->writeResponse();
         return true;
      }
   }
   return false;
}

bool redirectPositronToLastOpened(const boost::shared_ptr<http::Request> pRequest,
                          const r_util::SessionContext& context,
                          const boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   if (pRequest->uri() == "/")
   {
      std::string lastOpenedFolder;
      Error error = positron::getSessionFolder(context.scope.sessionId(), &lastOpenedFolder);
      if (error)
      {
         LOG_WARNING_MESSAGE("Failed to get last opened folder for session " + context.scope.id() +
                             + "for user " + context.username + ": " + error.getMessage());
      }
      else if (!lastOpenedFolder.empty())
      {
         ptrConnection->response().setMovedTemporarily(*pRequest, lastOpenedFolder);
         ptrConnection->writeResponse();
         return true;
      }
   }
   return false;
}

bool rerouteEncodedPortRequest(const r_util::SessionContext& context,
                               const http::ErrorHandler& errorHandler,
                               const boost::shared_ptr<http::Request> pRequest,
                               const boost::shared_ptr<AsyncConnectionContext> pContext,
                               boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // route requests to encoded ports to their appropriate endpoints
   boost::smatch match;
   boost::regex re("(.*/s/[^/]+)?/p/([0-9a-z]{8})([/?].*|$)");
   if (regex_utils::match(pRequest->uri(), match, re))
   {
      // First check for the portToken in the request's headers since this is the fastest lookup
      std::string portToken = pRequest->cookieValue(kPortTokenCookie);
      std::string proxyUrl = "/proxy/";

      // Use variables here to maintain to prevent the values being lost in the lambda later on
      const std::string sessionId = match.str(1);
      const std::string securePort = match.str(2);
      const std::string proxiedPath = match.str(3);

      if (!portToken.empty())
      {
         LOG_DEBUG_MESSAGE(
            "Found port token in cookie for session " +
            pContext->sessionIdentifier() +
            " and URI " +
            pRequest->debugInfo());
         int port = detransformPort(pContext, securePort, &portToken, ptrConnection);

         if (port < 0)
         {
            LOG_WARNING_MESSAGE("Attempt to detransform port value returned a negative port number."
                                " Request will not be proxied.");
            return false;
         }

         std::string cookieProxyUrl = sessionId + proxyUrl + std::to_string(port) + proxiedPath;

         LOG_DEBUG_MESSAGE("Proxying session http server request using port-token cookie to: " + cookieProxyUrl);

         // proxy the request to the /proxy/port endpoint
         pRequest->setUri(cookieProxyUrl);
         proxyRequestToSession(pContext, errorHandler);
      }
      else
      {
         LOG_DEBUG_MESSAGE("Proxying session http server request without port-token cookie: " + pRequest->debugInfo());

         // Logic within the onComplete lambda below is duplicated outside of this else
         // to prevent deadlocking that occured when a condition variable was used.
         LOG_DEBUG_MESSAGE(
            "Retrieving port token from launcher for session " +
            pContext->sessionIdentifier() +
            " and URI " +
            pRequest->debugInfo());

         Error error = job_launcher::launcherClient()->getSessionJob(pContext->sessionIdentifier(),
                                                       pContext->context().username,
                                                       false, false,

            [pContext, ptrConnection, pRequest, proxyUrl, context, errorHandler, sessionId, securePort, proxiedPath]
            (const rstudio::job_launcher::impls::JobPtr& pJob)
            {
               std::string portToken;
               retrievePortTokenFromJob(pContext->context().username,
                                        pContext->sessionIdentifier(),
                                        pJob,
                                        &portToken);
               int port = detransformPort(pContext, securePort, &portToken, ptrConnection);
               // this is done after detransformPort because it may change the value of portToken
               addPortTokenCookie(portToken, pContext);
               if (port > -1)
               {
                  std::string jobProxyUrl = sessionId + proxyUrl + std::to_string(port) + proxiedPath;

                  LOG_DEBUG_MESSAGE("Proxying session http server request from job to: " + jobProxyUrl);

                  // proxy the request to the /proxy/port endpoint
                  pRequest->setUri(jobProxyUrl);
                  proxyRequestToSession(pContext, errorHandler);
               }
            },
         errorHandler);

         if (error)
         {
            error.addProperty("context", "Failed to get port token for request " + pRequest->uri());
            LOG_ERROR(error);
         }
      }
      return true;
   }
   return false;
}

void proxyJupyterRequest(const r_util::SessionContext& context,
                         boost::shared_ptr<http::AsyncConnection> ptrConnection,
                         const http::ErrorHandler& errorHandler)
{
   // construct Jupyter request
   boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
   pRequest->assign(ptrConnection->request());

   // rewrite the URL to not include the /jupyter prefix, which we artificially added
   // ourselves within this process to facilitate with routing the request to the correct module
   removePrefixFromRequestUri("/jupyter", pRequest);

   if (rejectExposedPortRequest(pRequest, ptrConnection))
      return;

   // create connection context associated with the request
   boost::shared_ptr<AsyncConnectionContext> pContext =
         boost::make_shared<AsyncConnectionContext>(RequestType::Jupyter,
                                                    pRequest,
                                                    context,
                                                    ptrConnection);

   if (shouldRefreshJupyterCredentials(pRequest->uri()))
      auth::handler::UserSession::updateSessionLastActiveTime(context.username);

   // apply optional proxy filter - this may load balance this request to another server
   if (session_proxy::applyProxyFilter(pContext->connection(), pRequest, context))
      return;

   if (!rerouteEncodedPortRequest(context, errorHandler, pRequest, pContext, ptrConnection))
   {
      proxyRequestToSession(pContext, errorHandler);
   }
}


void proxyVSCodeRequest(const r_util::SessionContext& context,
                        boost::shared_ptr<http::AsyncConnection> ptrConnection,
                        const http::ErrorHandler& errorHandler)
{
   // construct request
   boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
   pRequest->assign(ptrConnection->request());

   // apply optional proxy filter - this may load balance this request to another server
   // unlike jupyter, do this before removing the /vscode prefix because it's required
   // by the session context filter to properly route the request on the other node.
   if (session_proxy::applyProxyFilter(ptrConnection, pRequest, context))
      return;

   // rewrite the URL to not include the vscode prefix, added in the session context filter
   // to facilitate with routing the request to the correct module
   removePrefixFromRequestUri("/vscode", pRequest);

   if (rejectExposedPortRequest(pRequest, ptrConnection))
      return;

   if (shouldRefreshVSCodeCredentials(pRequest->uri()))
      auth::handler::UserSession::updateSessionLastActiveTime(context.username);

   if (pRequest->uri().find("?folder=") != std::string::npos)
   {
      std::string folderUri(pRequest->uri().substr(pRequest->uri().find("?folder=")));
      Error error = vscode::setSessionFolder(context.scope.sessionId(), folderUri);
      if (error)
      {
         LOG_WARNING_MESSAGE("Could not set last opened folder for session " + context.scope.id() +
                             "for user " + context.username + ": " + error.getMessage());
      }
   }
   else if (redirectVSCodeToLastOpened(pRequest, context, ptrConnection))
      return;

   // create connection context associated with the request
   boost::shared_ptr<AsyncConnectionContext> pContext =
       boost::make_shared<AsyncConnectionContext>(RequestType::VSCode,
                                                  pRequest,
                                                  context,
                                                  ptrConnection);

   if (!rerouteEncodedPortRequest(context, errorHandler, pRequest, pContext, ptrConnection))
      proxyRequestToSession(pContext, errorHandler);
}

void proxyPositronRequest(const r_util::SessionContext& context,
                          boost::shared_ptr<http::AsyncConnection> ptrConnection,
                          const http::ErrorHandler& errorHandler)
{
   // construct request
   boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
   pRequest->assign(ptrConnection->request());

   // apply optional proxy filter - this may load balance this request to another server
   // unlike jupyter, do this before removing the /positron prefix because it's required
   // by the session context filter to properly route the request on the other node.
   if (session_proxy::applyProxyFilter(ptrConnection, pRequest, context))
      return;

   // rewrite the URL to not include the positron prefix, added in the session context filter
   // to facilitate with routing the request to the correct module
   removePrefixFromRequestUri("/positron", pRequest);

   if (rejectExposedPortRequest(pRequest, ptrConnection))
      return;

   if (pRequest->uri().find("?folder=") != std::string::npos)
   {
      std::string folderUri(pRequest->uri().substr(pRequest->uri().find("?folder=")));
      Error error = positron::setSessionFolder(context.scope.sessionId(), folderUri);
      if (error)
      {
         LOG_WARNING_MESSAGE("Could not set last opened folder for session " + context.scope.id() +
                             "for user " + context.username + ": " + error.getMessage());
      }
   }
   else if (redirectPositronToLastOpened(pRequest, context, ptrConnection))
      return;

   // create connection context associated with the request
   boost::shared_ptr<AsyncConnectionContext> pContext =
       boost::make_shared<AsyncConnectionContext>(RequestType::Positron,
                                                  pRequest,
                                                  context,
                                                  ptrConnection);

   if (!rerouteEncodedPortRequest(context, errorHandler, pRequest, pContext, ptrConnection))
      proxyRequestToSession(pContext, errorHandler);
}


bool proxyLocalhostRequest(
      http::Request& request,
      const std::string& port,
      const r_util::SessionContext& context,
      boost::shared_ptr<http::AsyncConnection> ptrConnection,
      const LocalhostResponseHandler& responseHandler,
      const http::ErrorHandler& errorHandler)
{
   if (!job_launcher::launcherSessionsEnabled())
   {
      // not proxying the request
      return false;
   }

   LOG_DEBUG_MESSAGE("Proxy launcher to localhost port request: " + request.debugInfo() + " for port: " + port);

   // find the job information for the requested session
   std::string project = http::util::urlEncode(context.scope.projectId().asString());
   const std::string sessionIdentifier = project + context.scope.id();
   std::string sessionSslCert;
   SessionJobInfo jobInfo;

   rstudio::job_launcher::client::SessionEndpoint sessionEndpoint;
   bool hasCachedEndpoint = job_launcher::getCachedSessionEndpoint(sessionIdentifier, context.username, &sessionEndpoint);

   if (isSessionSslEnabled(context.scope.isVSCode()))
   {
      if (useSessionSslAutoCert())
      {
         if (!getCachedSessionJobInfo(sessionIdentifier, context.username, &jobInfo))
         {
            if (hasCachedEndpoint)
            {
               // copy the request over to a new shared_ptr so we can capture it
               boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
               pRequest->assign(request);

               LOG_DEBUG_MESSAGE("Has cached endpoint but no sessionSslCert - proxy localhost port - fetching session Ssl cert: " + request.debugInfo() + " and port: " + port);
               getLauncherSessionJobInfo(context.scope.sessionId(), context.username,
                  [=](const SessionJobInfo& jobInfo, const bool cachedJobInfo)
                  {
                     proxyLocalhostRequest(*pRequest, port, context, ptrConnection,
                                           responseHandler, errorHandler);
                  },
                  [=](const core::Error& error) {
                     Error lookupErr = error;
                     lookupErr.addProperty("description", "Error in job lookup for uncached sessionSslCert for session: " + sessionIdentifier);
                     LOG_ERROR(lookupErr);

                     errorHandler(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
                  }, "proxy localhost request");
               return true;
            }
            else
               LOG_DEBUG_MESSAGE("No cached endpoint or sessionSslCert");
         }
         else
            sessionSslCert = jobInfo.sessionSslCert;
      }
      else
         sessionSslCert = getSessionSslCertAuthority();
   }

   if (hasCachedEndpoint)
   {
      // copy the request over to a new shared_ptr so we can capture it
      boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
      pRequest->assign(request);

      auth::handler::UserSession::updateSessionLastActiveTime(context.username);

      // To implement the proxying of a local application socket with RStudio, it starts a session proxy server
      // specific for this task. The rserver proxies to it, possibly over ssl, and the session proxy server proxies that
      // request to the application's server via a localhost connection.
      // This call looks at the session output to find the port that the session proxy has bound to.
      // Might be worth a future optimization to allow "direct proxy mode" where workbench uses "port" here, not
      // "proxyPort" since rserver could proxy directly to some apps, over ssl if they support it.
      Error error =  getSessionProxyPort(sessionIdentifier, context.username,
       [=](bool fromCache, const std::string& proxyPort)
       {
          int connectionTimeout = getServerIntOption(kLauncherSessionsConnectionTimeoutSeconds, 0);
          const boost::posix_time::time_duration& timeoutDuration = connectionTimeout == 0 ?
                                                                     boost::posix_time::time_duration(boost::posix_time::pos_infin) :
                                                                     boost::posix_time::seconds(connectionTimeout);
          // set the host
          pRequest->setHost(core::http::URL::formatHostPort(sessionEndpoint.host, proxyPort));

          // set the proxying port so the session proxy knows where to forward the request
          pRequest->setHeader(kRStudioSessionProxyPort, port);

          // forward this request to the desired port, but to the IP address of the host
          // that is running this particular session
          boost::shared_ptr<http::IAsyncClient> pClient;
          if (isSessionSslEnabled(context.scope.isVSCode()))
          {
             LOG_DEBUG_MESSAGE("Proxy request: " + (*pRequest).debugInfo() + " to localhost port of " + core::http::URL::formatAddress("https", sessionEndpoint.host, proxyPort));
             pClient.reset(new server_core::http::LocalhostAsyncClientSsl(ptrConnection->ioContext(),
                                                                          sessionEndpoint.host,
                                                                          proxyPort,
                                                                          server::getServerBoolOption(kSessionSslVerifyCerts),
                                                                          sessionSslCert,
                                                                          timeoutDuration,
                                                                          "",
                                                                          getSessionSslVerifyAddress()));
          }
          else
          {
             LOG_DEBUG_MESSAGE("Proxy request: " + (*pRequest).debugInfo() + " to localhost port of " + core::http::URL::formatAddress("http", sessionEndpoint.host, proxyPort));
             pClient.reset(new server_core::http::LocalhostAsyncClient(ptrConnection->ioContext(),
                                                                       sessionEndpoint.host,
                                                                       proxyPort,
                                                                       timeoutDuration));
          }
          // Use one handler thread shared between AsyncClient and AsyncConnection
          pClient->setStrand(&(ptrConnection->getStrand()));
          pClient->request().assign(*pRequest);

          http::ErrorHandler onError = errorHandler;

          if (fromCache)
          {
             onError = [=](const Error& error)
             {
                LOG_DEBUG_MESSAGE("Error in proxy localhost port - fromCache: " + error.asString() + " - retrying");

                // the port was served from cache - it is possible that it could be stale
                // in case of error, retry the proxy operation after removing the invalid entry
                removeCachedSessionProxyPort(sessionIdentifier, context.username);
                proxyLocalhostRequest(*pRequest, port, context, ptrConnection, responseHandler, errorHandler);
             };
          }

          // execute request
          const std::string& baseAddress= sessionEndpoint.host;
          pClient->execute(boost::bind(responseHandler, _1, baseAddress, pClient), onError);
       }, errorHandler);

      if (error)
      {
         errorHandler(error);
         return true;
      }
   }
   else
   {
      LOG_ERROR_MESSAGE("No proxy endpoint available for session id " + sessionIdentifier);
      errorHandler(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
   }

   return true;
}

Error runVerifyInstallationSession(core::system::User& user,
                                   bool* pHandled)
{
   Error error = Success();

   if (core::system::effectiveUserIsRoot())
   {
      std::ostringstream errorMsg;
      errorMsg << "Currently running as root user. "
               << "This is strongly discouraged, and may indicate user mappings are incorrect."
               << "\nPlease ensure user mappings are correct.";
      return core::systemError(boost::system::errc::permission_denied, errorMsg.str(), ERROR_LOCATION);
   }

   // verify that the program user is the currently running user
   std::string programUser = options().serverUser();
   if (!programUser.empty() &&
       user.getUsername() != programUser)
   {
      std::ostringstream errorMsg;
      errorMsg << "Program user " << programUser
               << " specified but running as user " << user.getUsername()
               << "\nPlease ensure user mappings are correct.";
      return core::systemError(boost::system::errc::permission_denied, errorMsg.str(), ERROR_LOCATION);
   }

   // verify that the currently executing user is part of an acceptable group
   // we can only do this if we are configured to use the default server user
   // otherwise, administrators can set the user groups to whatever they desire
   if (programUser == "rstudio-server")
   {
      core::system::group::Group group;
      error = core::system::group::groupFromName("rstudio-server", &group);
      if (error)
         return error;

      bool programUserHasCorrectGroup = false;

      if (user.getGroupId() == group.groupId)
         programUserHasCorrectGroup = true;
      else
      {
         BOOST_FOREACH(const std::string& member, group.members)
         {
            if (member == programUser)
            {
               programUserHasCorrectGroup = true;
               break;
            }
         }
      }

      if (!programUserHasCorrectGroup)
      {
         std::ostringstream errorMsg;
         errorMsg << "Program user rstudio-server"
                  << " does not belong to group rstudio-server."
                  << "\nPlease ensure user and group mappings are correct.";
         return core::systemError(boost::system::errc::permission_denied, errorMsg.str(), ERROR_LOCATION);
      }
   }

   // perform launcher diagnostics (if launcher configuration is enabled)
   std::cout << "Checking Job Launcher configuration..." << std::endl;
   bool launcherSessionsEnabled = getServerBoolOption(kLauncherSessionsEnabled);
   bool hasLauncherAddress = !getServerStringOption(kLauncherAddress).empty();
   bool launcherEnabled = launcherSessionsEnabled || hasLauncherAddress;

   if (!launcherEnabled)
   {
      std::cout << "Job Launcher integration not configured" << std::endl;
      *pHandled = false;
      return Success();
   }

   *pHandled = launcherSessionsEnabled;

   // ensure we have a user specified to run launcher commands as
   if (getServerStringOption(kVerifyInstallationUserOption).empty())
   {
      std::cout << "No Job Launcher user specified with option " kVerifyInstallationUserOption
                   " - rerun with --" kVerifyInstallationUserOption " to test Launcher configuration"
                << std::endl;
      return Success();
   }

   if (getServerStringOption(kVerifyInstallationUserOption) == options().serverUser())
   {
      std::cout << "Cannot test Job Launcher configuration when " kVerifyInstallationUserOption
                   " is set to the server user. Rerun with a regular user to test Launcher configuration"
                << std::endl;
      return Success();
   }

   // check for supplied test
   std::string test = getServerStringOption(kVerifyInstallationTestOption);
   if (!test.empty())
   {
      if (test != "r-sessions" &&
          test != "adhoc-jobs" &&
          test != "jupyter-sessions" &&
          test != "vscode-sessions")
      {
         std::cout << "Invalid test specified. " << std::endl <<
                      "Available tests: r-sessions adhoc-jobs jupyter-sessions vscode-sessions" << std::endl;
         return Success();
      }
   }

   error = verifyJobLauncher(test);
   if (error)
      return error;

   return Success();
}

void removeCachedSessionProxyPort(const std::string& sessionId,
                                  const std::string& username)
{
   std::string key = getSessionCacheKey(sessionId, username);
   s_sessionProxyPortCache.remove(key);
}

void cacheSessionJobInfo(const std::string& sessionId,
                         const std::string& username,
                         SessionJobInfo& jobInfo)
{
   std::string key = getSessionCacheKey(sessionId, username);
   jobInfo.cacheTime = boost::posix_time::microsec_clock::universal_time();
   s_sessionJobInfoCache.insert(key, jobInfo);
   LOG_DEBUG_MESSAGE("Cached session job info: " + key + " new size: " + std::to_string(s_sessionJobInfoCache.size()));
}

void removeCachedSessionJobInfo(const std::string& sessionId,
                                const std::string& username)
{
   std::string key = getSessionCacheKey(sessionId, username);
   SessionJobInfo jobInfo;
   if (s_sessionJobInfoCache.get(key, &jobInfo))
   {
      // If using session ssl with a custom cert, need to free up the SslContext it has cached for us when the job ends
      if (!jobInfo.sessionSslCert.empty())
          http::ssl::SslContextCache::removeCertFromCache(server::getServerBoolOption(kSessionSslVerifyCerts), jobInfo.sessionSslCert);
   }
   s_sessionJobInfoCache.remove(key);
}

bool getCachedSessionJobInfo(const std::string& sessionId,
                             const std::string& username,
                             SessionJobInfo* pJobInfo)
{
   std::string key = getSessionCacheKey(sessionId, username);
   return s_sessionJobInfoCache.get(key, pJobInfo);
}

} // namespace overlay
} // namespace session_proxy
} // namespace server
} // namespace rstudio
