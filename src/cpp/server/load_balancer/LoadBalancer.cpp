/*
 * LoadBalancer.cpp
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

#define RSTUDIO_DEBUG_MACROS_DISABLED

#include "LoadBalancer.hpp"

#include <set>

#include <boost/foreach.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/join.hpp>

#include <core/DistributedEvents.hpp>
#include <core/FileSerializer.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>

#include <core/system/PosixSystem.hpp>

#include <shared_core/json/Json.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>

#include <server_core/ServerDatabase.hpp>

#include <server/ServerObject.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerScheduler.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server/ServerConstants.hpp>
#include <server/session/ServerSessionManager.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server/gatekeeper/FeatureGating.hpp>


#include <session/SessionConstants.hpp>
#include <session/SessionWorkspaces.hpp>
#include <session/SessionRoute.hpp>

#include <server/load_balancer/Config.hpp>
#include "Common.hpp"
#include "LauncherLoadBalancer.hpp"
#include "LoadBalancerDb.hpp"
#include "NodeStatus.hpp"
#include "NodeSelector.hpp"
#include "SessionProxy.hpp"
#include "../ServerDistributedEvents.hpp"
#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace load_balancer {
  
namespace {

bool s_loadBalancingEnabled = false;
bool s_loadBalancingEnabledSet = false;

// Forward declarations

bool loadBalancerProxyFilter(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                             boost::shared_ptr<core::http::Request> pRequest,
                             const core::r_util::SessionContext& context,
                             const session_proxy::ClientHandler& clientHandler);

void filterSessionLaunch(core::r_util::SessionLaunchProfile* pProfile)
{
   // add the RSTUDIO_SESSION_ROUTE environment variable so that sessions can
   // participate in preventing race conditions where a session is
   // simultaneously created on more than one node. this value includes
   // the scope (project and id) and the IP address of the current node.
   session::SessionRoute route(pProfile->context.scope,
                               config().localNode().toString());
   core::system::setenv(&(pProfile->config.environment),
                        kRStudioSessionRoute,
                        session::routeToString(route));

   if (loadBalanceWorkspaces() && pProfile->context.scope.isWorkspaces())
   {
      core::system::setenv(&(pProfile->config.environment), "PWB_LOAD_BALANCE_WORKSPACES", "true");
   }
}

void proxyFailed(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                 boost::shared_ptr<core::http::Request> pRequest)
{
   http::Response response;
   LOG_DEBUG_MESSAGE("Proxy request to load balanced node failed: " + pRequest->debugInfo());

   response.setError(http::status::BadGateway,
                     "Unable to reach RStudio Server: " + pRequest->debugInfo());
   ptrConnection->writeResponse(response);
}

void proxyRejected(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                 boost::shared_ptr<core::http::Request> pRequest)
{
   http::Response response;
   LOG_DEBUG_MESSAGE("Proxy request to load balanced node rejected - stale cached endpoint on sender: " + pRequest->debugInfo());

   response.setError(kProxyRejectStatusCode, "Session not on this node");
   ptrConnection->writeResponse(response);
}

void unauthorizedNode(boost::shared_ptr<http::Response> pResponse)
{
   pResponse->setError(http::status::Forbidden, "Request from unknown sender.");
}

void handleSelectNodes(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      boost::shared_ptr<core::http::Request> pRequest,
      std::vector<Node> nodes)
{
   if (nodes.size() > 0)
   {
      if (log::isLogLevel(log::LogLevel::DEBUG))
      {
         std::ostringstream nodesOut;
         bool first = true;
         BOOST_FOREACH(const Node& node, nodes)
         {
            if (!first)
               nodesOut << std::string(", ");
            nodesOut << node.toString();
            if (first)
               first = false;
         }

         LOG_DEBUG_MESSAGE("Start new session with node list: " + nodesOut.str() + " for: " + pRequest->debugInfo());
      }

      SessionProxy::start(nodes,
                          ptrConnection,
                          pRequest,
                          core::http::Headers(),
                          false,
                          // the handler for rejected requests: node status requests should never be rejected
                          boost::bind(proxyFailed, ptrConnection, pRequest),
                          // the error handler
                          boost::bind(proxyFailed, ptrConnection, pRequest));
   }
   else
   {
      DIAGNOSTICS("Unable to find any nodes to proxy to",
                  pRequest->debugInfo());

      proxyFailed(ptrConnection, pRequest);
   }
}

void handleNodeStatus(
      const r_util::SessionContext& context,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      boost::shared_ptr<core::http::Request> pRequest,
      std::vector<NodeStatus> nodeStatus)
{
   selectNodes(context,
               nodeStatus,
               boost::bind(handleSelectNodes, ptrConnection, pRequest, _1));
}

void existingSessionFailed(
      const r_util::SessionContext& context,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      boost::shared_ptr<core::http::Request> pRequest)
{
   DIAGNOSTICS("Unable to locate session - checking node status for new session start",
               pRequest->debugInfo(),
               context);

   // discover the current status of all of the nodes
   nodeStatus(ptrConnection->ioContext(),
              boost::bind(handleNodeStatus, context, ptrConnection, pRequest, _1),
              true /* excludeMissedCheckIn */);
}

void retryJobSessionProxy(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                          boost::shared_ptr<core::http::Request> pRequest,
                          const core::r_util::SessionContext& context,
                          const session_proxy::ClientHandler& clientHandler)
{
    // try again in case we have stale job info
    job_launcher::removeSessionCaches(context.scope.sessionId(), context.username);
    if (!loadBalancerProxyFilter(ptrConnection, pRequest, context, clientHandler))
    {
       // This should never happen because we will identify it as a job launcher session again
       // and the cache has been cleared so it needs to at least do a loopback proxy request
       LOG_ERROR_MESSAGE("Proxy filter for job launcher session did not handle the request");
       proxyFailed(ptrConnection, pRequest);
    }
}

void jobLauncherProxyRejected(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      boost::shared_ptr<core::http::Request> pRequest,
      const r_util::SessionContext& context,
      const session_proxy::ClientHandler& clientHandler,
      const bool cachedJobInfo,
      const std::string& nodeDebug)
{
   if (cachedJobInfo)
   {
      LOG_DEBUG_MESSAGE("Proxy to rserver in cluster failed using cached endpoint with " +
                        nodeDebug + " - retrying");
      retryJobSessionProxy(ptrConnection, pRequest, context, clientHandler);
   }
   else
   {
      LOG_ERROR_MESSAGE("Proxy to rserver cluster member rejecting proxy request " + pRequest->debugInfo() + ": " + nodeDebug);
      proxyFailed(ptrConnection, pRequest);
   }
}

// Can we tell from the cache whether it's ok to skip the load balancing proxy filter and handle this
// request on this node as normal.
bool isCachedNeedsLocalProxy(const std::string& sessionId, const std::string& username)
{
   session_proxy::overlay::SessionJobInfo jobInfo;
   if (session_proxy::overlay::getCachedSessionJobInfo(sessionId, username, &jobInfo))
   {
      Node jobNode;
      bool clusterNode = config().findNodeForJobEndpoint(jobInfo, &jobNode);
      // It's not a local session so make a direct connection without proxying to another rserver
      // Possibly we should add cluster-type to the JobInfo and base this on that?
      if (!clusterNode)
      {
         return false;
      }
      // If it's a cluster node, we'll proxy to the local server unless it's for this node
      if (clusterNode && jobNode == config().localNode())
      {
         return false;
      }
   }
   return true;
}

bool loadBalancerProxyFilter(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                 boost::shared_ptr<core::http::Request> pRequest,
                 const core::r_util::SessionContext& context,
                 const session_proxy::ClientHandler& clientHandler)
{
   bool isWorkspaces = context.scope.isWorkspaces();
   // loadBalanceWorkspaces = false is a new option where rworkspaces can start on more than one node and so will not
   // have to search the cluster, or balance to the node with the fewest processes.
   if (isWorkspaces && !loadBalanceWorkspaces())
      return false;

   bool jobLauncherSession = getServerBoolOption(kLauncherSessionsEnabled) && !isWorkspaces;
   // leave the request alone if it came from us
   std::string via = pRequest->headerValue(kViaHeader);
   bool alreadyProxied = boost::algorithm::contains(via, kViaHeaderValue);

   std::string hostNode = pRequest->queryParamValue("host_node");

   // Host node is used to direct the request to a specific node that's independent of the session, for project sharing
   if (jobLauncherSession && hostNode.empty())
   {
      // If the job launcher is using a different cluster or local routing is disabled proxy requests directly from this rserver to the session
      if (!config().launcherLocalProxy())
         return false;

      // An optimization to avoid a loopback request if we need to lookup the job endpoint and find it's for this node
      if (!isCachedNeedsLocalProxy(context.scope.sessionId(), context.username))
      {
         return false;
      }

      session_proxy::overlay::getLauncherSessionJobInfo(context.scope.sessionId(), context.username,
         [=](const session_proxy::overlay::SessionJobInfo& jobInfo, bool cachedJobInfo)
         {
            std::string nodeDebug;
            // Look for an rserver cluster node that matches the job's ip/host - if we don't find one, send it directly
            Node jobNode;
            std::vector<Node> nodes;
            if (jobInfo.endpoints.size() == 0)
            {
                LOG_ERROR_MESSAGE("No endpoints found for job launcher session - rejecting request: " + pRequest->debugInfo());
                proxyFailed(ptrConnection, pRequest);
                return;
            }
            if (config().findNodeForJobEndpoint(jobInfo, &jobNode))
            {
               bool isLocalNode = jobNode == config().localNode();
               if (alreadyProxied && !isLocalNode)
               {
                   // We've already proxied, and the node doesn't match - need to retry with a clean cache
                   if (cachedJobInfo)
                   {
                      // If we used cached info, clear the cache and retry
                      LOG_DEBUG_MESSAGE("Received proxy request for launcher session on a different node: " + jobNode.host + " - clearing endpoints cache and retrying");
                      retryJobSessionProxy(ptrConnection, pRequest, context, clientHandler);
                   }
                   else
                   {
                      // Return an error so the other node will clear it's cache and retry
                      LOG_DEBUG_MESSAGE("Rejecting proxy request for launcher session on a different node: " + jobNode.host);
                      proxyRejected(ptrConnection, pRequest);
                   }
                   return;
               }
               nodeDebug = (isLocalNode ? "loopback request to this node: " : "remote node job endpoint: ") + jobNode.host;

               LOG_DEBUG_MESSAGE("Proxying job launcher session for a " + nodeDebug + " with uri: " + pRequest->debugInfo());
            }
            else
            {
               // Use a loopback connection to this node handle this request
               jobNode = config().localNode();

               nodeDebug = "loopback proxy for non-cluster jobEndpoint: " + jobInfo.endpoints.front().host;

               LOG_DEBUG_MESSAGE("Using " + nodeDebug + " for: " + pRequest->debugInfo());
            }

            // Proxy the request to the server node that is running the job
            nodes.push_back(jobNode);

            core::http::Headers headers;

            // require a session on the receiving node (maybe not needed for job launcher sessions?)
            headers.push_back(core::http::Header(kRStudioSessionRequiredHeader, "1"));

            SessionProxy::start(
               nodes,
               ptrConnection,
               pRequest,
               headers,
               false,
               // for when the other node rejects the request and asks us to clear caches and retry the proxy
               boost::bind(jobLauncherProxyRejected, ptrConnection, pRequest, context, clientHandler, cachedJobInfo, nodeDebug),
               // for other proxy errors
               boost::bind(proxyFailed, ptrConnection, pRequest),
               clientHandler);
         },
         [=](const core::Error& error)
         {
            // Unreachable session error
            Error newError = error;
            newError.addProperty("description", "Unable to get job endpoints for load balancer proxy");
            LOG_ERROR(newError);
            proxyFailed(ptrConnection, pRequest);
         }, "load balancing proxy filter for: " + pRequest->debugInfo());

       return true;
   }

   // handle the request if proxied from another rserver in the cluster
   if (alreadyProxied)
   {
      LOG_DEBUG_MESSAGE("Load balancing filter: local processing of previously balanced request: " + pRequest->debugInfo());
      return false;
   }

   std::vector<Node> nodes;
   core::http::Headers headers;

   // check to see if the host node has been specified already
   if (!hostNode.empty())
   {
      if (!config().isValidNode(hostNode, "host_node query param"))
      {
         LOG_WARNING_MESSAGE("Warning host_node query param: " + hostNode + " not a valid load-balancer node: " + config().debugNodeList());

         // Ignoring invalid host_node parameters
         hostNode = std::string();
      }
      else
         LOG_DEBUG_MESSAGE("Load balancing - explicit proxy of request: " + pRequest->debugInfo() + ": to hostNode: " + hostNode);
   }

   bool fromCookie = false;
   if (hostNode.empty())
   {
      // no node specified;  look for a route hint
      Node route = connectionRoute(ptrConnection);

      fromCookie = !route.empty();

      if (fromCookie)
         LOG_DEBUG_MESSAGE("Load balancer using route cookie: " + pRequest->debugInfo() + ": " + route.host);

      // get the list of nodes (with route ordered first)
      nodes = config().onlineNodes(true, route);

      // require a session
      headers.push_back(core::http::Header(kRStudioSessionRequiredHeader, "1"));
   }
   else
   {
      // if so, route to the node specified (and don't require a session)
      nodes.push_back(Node(hostNode));
   }

   if (log::isLogLevel(log::LogLevel::DEBUG))
   {
      std::ostringstream nodesOut;
      bool first = true;
      BOOST_FOREACH(const Node& node, nodes)
      {
         if (!first)
            nodesOut << std::string(", ");
         nodesOut << node.toString();
         if (first)
         {
            first = false;
            if (fromCookie)
                nodesOut << " (from route-cookie)";
         }
      }

      LOG_DEBUG_MESSAGE("Start load balanced proxy with node list: " + nodesOut.str() + " for: " + pRequest->debugInfo());
   }


   // try to proxy to an existing R session on one of the nodes
   SessionProxy::start(
      nodes,
      ptrConnection,
      pRequest,
      headers,
      true,
      // this handler for rejected proxy requests should not happen unless its a job launcher session
      boost::bind(existingSessionFailed, context, ptrConnection, pRequest),
      // this is the regular proxy error handler
      boost::bind(existingSessionFailed, context, ptrConnection, pRequest),
      clientHandler);

   // true indicates we handled the request
   return true;
}

json::Object nodeAsJson(const Node& node)
{
   json::Object obj;
   obj["id"] = node.id;
   obj["host"] = node.host;
   obj["ipv4"] = node.ip;
   obj["port"] = node.port;
   obj["lastSeen"] = node.lastSeen;
   obj["status"] = node.dbStatus.serialize();

   return obj;
}

void loadBalancerRequestFilter(boost::asio::io_context& ioContext,
                               http::Request* pRequest,
                               http::RequestFilterContinuation continuation)
{
   if (boost::algorithm::contains(pRequest->path(), kLoadBalancerPath))
   {
      boost::shared_ptr<http::Response> pResponse = boost::make_shared<http::Response>();
      if (!load_balancer::verifyRequest(pRequest, pResponse))
      {
         continuation(pResponse);
         return;
      }
   }
   continuation(boost::shared_ptr<http::Response>());
}

bool sortByOnlineStatusThenID(const Node& pNode1,
                              const Node& pNode2)
{
   // Online nodes should be displayed before any other nodes
   if ((pNode1.dbStatus == StatusCode::Online) !=
       (pNode2.dbStatus == StatusCode::Online))
   {
      return pNode1.dbStatus == StatusCode::Online;
   }

   return pNode1.id < pNode2.id;
}

void retrySessionRpcProxy(boost::shared_ptr<http::Request> pRequest,
                          const std::string& sessionId,
                          const std::string& username,
                          const http::ResponseHandler& onResponse,
                          const http::ErrorHandler& onError)
{
   job_launcher::removeSessionCaches(sessionId, username);
   if (!proxySessionRpcRequest(pRequest, sessionId, username, onResponse, onError))
   {
      LOG_ERROR_MESSAGE("Failed to handle request in retry session rpc request"); // remove from cache failed?
      onError(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
   }
}

/*
 * For session rpc calls such as abort, this is the success callback for a session rpc request we proxied to an
 * intermediate rserver. It handles an explicit 'reject' response by flushing the caches and retrying. Otherwise,
 * just proxy the result back to the caller.
 */
void sessionRpcProxyResponse(
      const http::Response& response,
      boost::shared_ptr<http::Request> pRequest,
      const std::string& sessionId,
      const std::string& username,
      const bool cachedJobInfo,
      const std::string& nodeDebug,
      const http::ResponseHandler& onResponse,
      const http::ErrorHandler& onError)
{
   LOG_DEBUG_MESSAGE("In sessionRpcProxyResponse with code: " + std::to_string(response.statusCode()));

   if (response.statusCode() == load_balancer::kProxyRejectStatusCode)
   {
      if (cachedJobInfo)
      {
         LOG_DEBUG_MESSAGE("Proxy to rserver in cluster failed with " + nodeDebug + " - retrying");
         retrySessionRpcProxy(pRequest, sessionId, username, onResponse, onError);
      }
      else
      {
         LOG_ERROR_MESSAGE("Proxy session rpc to rserver cluster member rejected but job info is not cached - returning connection refused error");
         onError(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
      }
   }
   else
   {
      onResponse(response);
   }
}

std::string createServerRpcProxyAuthCookie(const std::string& username,
                                           const http::Request& request)
{
   using namespace http::secure_cookie;
   std::string identifier = username + kUserAndServerNodeDelim + kServerRpcNodePrefix + config().localNode().id;
   http::Cookie authCookie =
      createSecureCookie(kServerRpcCookieHeader, identifier, request,
                         boost::posix_time::time_duration(0, 5, 0, 0),
                         boost::none);
                         
   return authCookie.cookieHeaderValue();
}

void onJobInfoProxySessionRpc(const session_proxy::overlay::SessionJobInfo& jobInfo,
                              bool cachedJobInfo,
                              boost::shared_ptr<http::Request> &pRequest,
                              const bool alreadyProxied,
                              const std::string& sessionId,
                              const std::string username,
                              http::ResponseHandler onResponse,
                              http::ErrorHandler onError)
{
   if (jobInfo.endpoints.size() == 0)
   {
      LOG_ERROR_MESSAGE("No endpoints found for proxy rpc request: " + pRequest->debugInfo() + " for session: " + sessionId);
      onError(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
      return;
   }

   std::string nodeDebug;
   // Look for an rserver cluster node that matches the job's ip/host - if we don't find one, send it directly
   Node jobNode;
   //std::vector<Node> nodes;

   LOG_DEBUG_MESSAGE("In onJobInfo for proxySessionRpc for: " + pRequest->debugInfo() + " alreadyProxied: " + std::to_string(alreadyProxied));

   if (config().findNodeForJobEndpoint(jobInfo, &jobNode))
   {
      bool isLocalNode = jobNode == config().localNode();
      if (alreadyProxied && !isLocalNode)
      {
          // We've already proxied, and the node doesn't match - need to retry with a clean cache
          if (cachedJobInfo)
          {
             // If we used cached info, clear the cache and retry
             LOG_DEBUG_MESSAGE("Received proxy request for launcher session on a different node: " + jobNode.host + " - clearing endpoints cache and retrying");
             retrySessionRpcProxy(pRequest, sessionId, username, onResponse, onError);
          }
          else
          {
             // Return an error so the other node will clear it's cache and retry
             LOG_DEBUG_MESSAGE("Rejecting proxy session rpc request for launcher session on a different node: " + jobNode.host);
             onError(systemError(kProxyRejectStatusCode, ERROR_LOCATION));
          }
          return;
      }
      nodeDebug = (isLocalNode ? "loopback request to this node: " : "remote node job endpoint: ") + jobNode.host;

      LOG_DEBUG_MESSAGE("Proxying session rpc request for a " + nodeDebug + " with uri: " + pRequest->debugInfo());
   }
   else
   {
      // Use a loopback connection to this node handle this request
      jobNode = config().localNode();

      nodeDebug = "loopback proxy for non-cluster jobEndpoint: " + jobInfo.endpoints.front().host;

      LOG_DEBUG_MESSAGE("Proxy session rpc: " + nodeDebug + " for: " + pRequest->debugInfo());
   }

   // Proxy the request to the server node that is running the job
   core::http::Headers headers;

   // require a session on the receiving node (maybe not needed for job launcher sessions?)
   headers.push_back(core::http::Header(kRStudioSessionRequiredHeader, "1"));
   // Authorize this server-to-server request for the session user
   headers.push_back(core::http::Header(kServerRpcCookieHeader, createServerRpcProxyAuthCookie(username, *pRequest)));
   headers.push_back(viaHeader(*pRequest));

   // If this request came from rworkspaces, it will have the session-rpc-key in the request which is not
   // the same (and causes an error if we include it, even with a valiud cookie) for other servers in the cluster
   pRequest->removeHeader(kServerRpcSecretHeader);

   sendRequest(server::server()->ioContext(),
               jobNode,
               *pRequest,
               headers,
               boost::bind(sessionRpcProxyResponse, _1, pRequest, sessionId, username, cachedJobInfo,
                           nodeDebug, onResponse, onError),
               onError,
               boost::shared_ptr<core::http::AsyncConnection>(),
               session_proxy::ClientHandler(),
               config().connectionTimeout());
}

} // anonymous namespace


bool launcherLocalProxyEnabled()
{
   if (!isLoadBalanced() || !getServerBoolOption(kLauncherSessionsEnabled) || !config().launcherLocalProxy())
      return false;
   return true;
}

/* Returns true if we need to use the rserver proxy to send a request to a session with this endpoint */
bool needsServerProxy(const std::string& host)
{
   if (!launcherLocalProxyEnabled())
      return false;

   Node hostNode;
   bool clusterNode = config().findNodeForHost(host, &hostNode);
   return clusterNode && config().localNode() != hostNode;
}

// Route a session rpc request such as 'abort' to the local rserver when kLauncherDirectLoadBalancing is enabled
bool proxySessionRpcRequest(boost::shared_ptr<http::Request> pRequest,
                            const std::string& sessionId,
                            const std::string username,
                            http::ResponseHandler onResponse,
                            http::ErrorHandler onError)
{
   if (!launcherLocalProxyEnabled())
      return false;

   if (!isCachedNeedsLocalProxy(sessionId, username))
   {
      return false;
   }

   std::string via = pRequest->headerValue(kViaHeader);
   bool alreadyProxied = boost::algorithm::contains(via, kViaHeaderValue);

   LOG_DEBUG_MESSAGE("In proxySessionRpcRequest for: " + sessionId + " proxied: " + std::to_string(alreadyProxied) + " for: " + pRequest->debugInfo());

   session_proxy::overlay::getLauncherSessionJobInfo(sessionId, username,
               boost::bind(onJobInfoProxySessionRpc, _1, _2, pRequest, alreadyProxied, sessionId, username, onResponse, onError),
               onError, "proxySessionRpcRequest for: " + pRequest->debugInfo());

   return true;
}


/*
 * Route an rpc request targeted for the session that corresponds to a specified jobId
 * Note that unlike proxySessionRpcRequest where the pRequest param is handled by rserver, here
 * the pSessionRequest param is for the session itself. The only case needed right now is
 * for sending the session a distributed event so we are not passing in the URI of pSessionRequest.
 */
bool proxyJobSessionRpcRequest(boost::shared_ptr<http::Request> pSessionRequest,
                               const std::string& sessionId,
                               const std::string username,
                               const std::string jobId,
                               http::ResponseHandler onResponse,
                               http::ErrorHandler onError)
{
   if (!launcherLocalProxyEnabled())
      return false;

   // The only job session rpc request we need to proxy now is for distributed events
   if (pSessionRequest->uri() != kDistributedEventsEndpoint)
      return false;

   if (!isCachedNeedsLocalProxy(sessionId, username))
   {
      return false;
   }

   boost::shared_ptr<http::Request> pServerRequest = boost::make_shared<http::Request>();
   pServerRequest->assign(*pSessionRequest);
   pServerRequest->setUri(http::util::addQueryParam("/job_launcher_rpc/distribute_session_event", "jobId=" + http::util::urlEncode(jobId)));

   return proxySessionRpcRequest(pServerRequest, sessionId, username, onResponse, onError);
}

std::vector<std::string> extractForwardedIps(const std::string& forwarded)
{
   std::vector<std::string> ips;

   // Match RFC 7239 "for=" directive with either:
   //   Group 1: bare IPv4 address (for=192.0.2.60)
   //   Group 2: bracketed IPv6 address with optional quotes and optional port
   //            (for="[2001:db8::1]" or for=[2001:db8::1] or for="[2001:db8::1]:8787")
   boost::regex forRegex("for=(?:(\\d+\\.\\d+\\.\\d+\\.\\d+)|\"?\\[([^\\]]+)\\](?::\\d+)?\"?)");
   boost::smatch matches;

   std::string::const_iterator start = forwarded.begin();
   std::string::const_iterator end = forwarded.end();
   while (boost::regex_search(start, end, matches, forRegex))
   {
      if (matches[1].matched)
         ips.push_back(matches[1]);
      else if (matches[2].matched)
         ips.push_back(matches[2]);

      start = matches[0].second;
   }

   return ips;
}

bool verifyRequest(const http::Request* pRequest, boost::shared_ptr<http::Response> pResponse)
{
   std::string originator = pRequest->forwarded();
   std::vector<Node> nodes = config().nodes();

   std::vector<std::string> ips = extractForwardedIps(originator);

   for (const std::string& ip : ips)
   {
      // Accept messages from ourselves
      if (ip == "127.0.0.1" || ip == "::1")
         return true;

      // Otherwise, first search our list of known nodes for the request's IP
      auto it = std::find_if(nodes.begin(), nodes.end(),
                             [&ip](const Node& value)
                             { return value.ip == ip; });
      if (it != nodes.end())
      {
         return true;
      }

      // If we didn't find it, reread the nodes from the internal database and search the list again
      Error error = config().rereadNodes(&nodes);
      if (error)
      {
         error.addProperty("description", "Could not verify load-balancing host " + originator);
         unauthorizedNode(pResponse);
         LOG_ERROR(error);
      }

      it = std::find_if(nodes.begin(), nodes.end(),
                        [&ip](const Node& value)
                        { return value.ip == ip; });
      if (it != nodes.end())
      {
         return true;
      }
   }
   LOG_ERROR_MESSAGE("Attempt to validate request with Forwarded header: " + originator + " to " +
                     pRequest->debugInfo() + " failed. The request's IP could not be verified." );
   unauthorizedNode(pResponse);

   return false;
}

bool balanceRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                    const core::r_util::SessionContext& context)
{
   // leave the request alone if it came from us
   std::string via = ptrConnection->request().headerValue(kViaHeader);
   if (boost::algorithm::contains(via, kViaHeaderValue))
      return false;

   boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
   pRequest->assign(ptrConnection->request());

   LOG_DEBUG_MESSAGE("New load balanced request to launch new session - checking cluster capacity for: " + pRequest->debugInfo());

   nodeStatus(ptrConnection->ioContext(),
              boost::bind(handleNodeStatus, context, ptrConnection, pRequest, _1),
              true /* excludeMissingCheckIn */);

   // we've handled the request
   return true;
}

std::set<std::string> ipAddresses()
{
   return config().ipAddresses();
}

std::vector<Node> nodes()
{
   return config().nodes();
}

bool isLoadBalanced()
{
   std::string optionStr = server::options().getOverlayOption(kLoadBalancingEnabled);
   optionStr = boost::algorithm::trim_copy(optionStr);
   if (optionStr.empty())
   {
      core::FilePath lbConfigFile = core::system::xdg::systemConfigFile(kLoadBalancerConfig);
      s_loadBalancingEnabled = lbConfigFile.exists();
      if (s_loadBalancingEnabled)
      {
         LOG_WARNING_MESSAGE("Found " + lbConfigFile.getAbsolutePath() +
                             " - load balancing enabled for compatibility with 2023.06. Add: "
                             kLoadBalancingEnabled "=1 or 0 to rserver.conf to explicitly enable load balancing to remove this warning.");
      }
   }
   else
   {
      if (optionStr == "1")
         s_loadBalancingEnabled = true;
      else if (optionStr == "0")
         s_loadBalancingEnabled = false;
      else
      {
         s_loadBalancingEnabled = false;
         LOG_ERROR_MESSAGE("Invalid value for rserver.conf option: " kLoadBalancingEnabled "=" + optionStr + " - must be either 1 to enable or 0 to disable");
      }
   }

   s_loadBalancingEnabledSet = true;
   return s_loadBalancingEnabled;
}

Error distributeNodeStatus(const Node& node)
{
   if (!node.empty())
   {
      syncLauncherLoadBalancerNodeState();

      // create and send update node event
      json::Object data = nodeAsJson(node);
      DistributedEvent event(DistEvtServerNodeUpdate, data, "server");

      LOG_INFO_MESSAGE("Emit node update distributed event from " + node.id + " (" + node.host + "): " + node.getDbStatus());
      Error error = core::distributed_events::emitDistributedEvent(
          kDistEvtTargetServer, kDistEvtTargetServer, event);

      if (error)
         return error;
   }

   return Success();
}

Error distributeNodeStatus()
{
   return distributeNodeStatus(config().localNode());
}

bool reloadConfiguration()
{
   initAuditedJobsKey();

   LOG_INFO_MESSAGE("Reloading load-balancer configuration...");

   if (!isLoadBalanced())
   {
      LOG_INFO_MESSAGE("Load balancing disabled");
      return true;
   }

   // Using reloadConfig=true to avoid doubling-up initialization
   Error error = config().read(true);
   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to reload load-balancer configuration");
      LOG_ERROR(error);
   }
   else
   {
      LOG_INFO_MESSAGE("Successfully reloaded load-balancer configuration");

      // announce ourselves to the other nodes
      Error error = distributeNodeStatus();
      if (error)
      {
         error.addProperty("description",
            "Attempt to notify other nodes of our status after the reloaded configuration failed.");
      }
   }

   return !static_cast<bool>(error);
}

json::Array nodeListToJson(std::vector<Node> nodes, const std::string& protocol)
{
   json::Array jsonNodes;

   for (std::vector<Node>::iterator it = nodes.begin(); it != nodes.end(); it++)
   {
      json::Object node = nodeAsJson(*it);
      node["protocol"] = protocol;
      jsonNodes.push_back(node);
   }
   return jsonNodes;
}

json::Array getAllNodes()
{
   json::Array jsonNodes;

   boost::shared_ptr<IConnection> dbConnection;
   Error error = verifyConnection(&dbConnection, "load balancer get all nodes failed");
   if (error)
   {
      LOG_ERROR(error);
   }
   else
   {
      Cluster cluster;
      Error error = readCluster(&cluster, dbConnection);
      if (error)
         LOG_ERROR(error);

      std::vector<Node> nodes;
      error = readNodes(&nodes, dbConnection);
      if (error)
         LOG_ERROR(error);

      std::sort(nodes.begin(), nodes.end(), sortByOnlineStatusThenID);
      std::string protocol = cluster.getProtocolAsString();

      jsonNodes = nodeListToJson(nodes, protocol);
   }
   return jsonNodes;
}

json::Object resetCluster()
{
   Error error = config().resetCluster();
   if (error)
      LOG_ERROR(error);

   json::Object cluster;
   cluster["keyHash"] = config().cluster().keyHash;
   cluster["protocol"] = config().cluster().getProtocolAsString();
   return cluster;
}

Error deleteNode(const std::string& nodeId)
{
   Node node;
   Error error = config().deleteNode(nodeId, &node);

   // Because the deletion is triggered from the admin tool,
   // send the distributed event from a separate thread to avoid deadlock
   // Distribute the event regardless of if the database operation above failed
   thread::safeLaunchThread(
      [node]()
      {
         Error error = distributeNodeStatus(node);
         if (error)
         {
            error.addProperty("description",
               "Attempt to notify other nodes of the deletion of node " + node.id + " failed.");
            LOG_ERROR(error);
         }
      }
   );

   if (error)
      return error;

   return Success();
}

void handleDistributedEvent(const DistributedEvent& event)
{
   const json::Object& data = event.data();

   if (event.type() == DistEvtServerNodeUpdate)
   {
      LOG_INFO_MESSAGE("Received node update distributed event");
      std::string id, host, ip, port, lastSeen, status;
      Error error = json::readObject(data,
                                     "id", id,
                                     "host", host,
                                     "ipv4", ip,
                                     "port", port,
                                     "lastSeen", lastSeen,
                                     "status", status);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      Node node(id, host, ip, port, lastSeen, status);
      config().readNodeUpdate(node);

      syncLauncherLoadBalancerNodeState();
   }
}

Error initialize()
{
   initAuditedJobsKey();

   // maintain a persistent connection with Launcher to resync node state and retrieve audited jobs
   // quickly if it restarts for whatever reason
   monitorLauncher();
   
   if (!isLoadBalanced())
   {
      LOG_INFO_MESSAGE("Load balancing disabled");
      return Success();
   }

   Error error;
   s_loadBalancingEnabled =
      gatekeeper::isFeatureAllowed(core::gatekeeper::LoadBalancing, &error);

   if (error)
      return error;

   // read the current load balancing configuration, passing reloadConfig=false to initialize the config
   error = config().read(false);
   if (error)
      return error;

   // if we have a configuration then install the filters and handlers
   // required to implement load-balancing
   if (config().isActive())
   {
      LOG_INFO_MESSAGE("Load balancing enabled with local node address: " + config().localNode().toString());

      // set the proxy filter (this is what enables us to get in front
      // of all http requests that try to communicate with R sessions)
      server::session_proxy::setProxyFilter(loadBalancerProxyFilter);

      // When multi-session is enabled, its request filter calls load_balancer::verifyRequest, 
      // but when it is disable we need to manually set the request filter.
      if (!getServerBoolOption(kServerMultiSession))
         uri_handlers::setRequestFilter(loadBalancerRequestFilter);

      // register node status endpoints (this allows all of the nodes to
      // interrogate each other for their current status, e.g. load and
      // active R sessions)
      using namespace server::uri_handlers;
      add(kStatusPath, handleStatusRequest);
      addBlocking(kNodeStatusPath, handleNodeStatusRequest);

      // add a launch profile filter (this allows us to notify R sessions
      // which route they are on -- they use this to recover from race
      // conditions whereby an R session is created simultaneous on more
      // than one node)
      sessionManager().addSessionLaunchProfileFilter(filterSessionLaunch);

      // add an event handler to learn about status changes from nodes
      // that happen after the initial database read
      distributed_events::addServerDistributedEventHandler(handleDistributedEvent);

      if (!options().verifyInstallation())
      {
         // schedule distributed event to announce ourselves to the other nodes
         // once the http server is started
         // scheduling this during verifyInstallation will cause rsession to hang
         scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(new PeriodicCommand(
            boost::posix_time::seconds(5),
            []()
            {
               Error error = distributeNodeStatus();
               if (error)
               {
                  error.addProperty("description",
                     "Attempt to notify other nodes of this node's status failed.");
                  LOG_ERROR(error);
               }
               return false;
            },
            true
         )));

         // schedule a periodic command to make sure we update load balance state
         // of the local launcher to make sure the state does not stay out of sync
         // if it changes process IDs (such as after a crash)
         scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(new PeriodicCommand(
            boost::posix_time::seconds(60),
            []()
            {
               syncLauncherLoadBalancerNodeState();
               return true;
            },
            true
         )));

      }
   }

   return Success();
}

void stopNode()
{
   config().stopLocalNode();
   Error error = distributeNodeStatus();
   if (error)
   {
      error.addProperty("description",
         "Attempt to notify other nodes of this node going offline failed.");
      LOG_ERROR(error);
   }
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
