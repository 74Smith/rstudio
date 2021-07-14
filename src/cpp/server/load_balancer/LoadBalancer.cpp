/*
 * LoadBalancer.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include "LoadBalancer.hpp"

#include <set>

#include <boost/foreach.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/join.hpp>

#include <shared_core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <shared_core/SafeConvert.hpp>

#include <core/system/PosixSystem.hpp>

#include <shared_core/json/Json.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>

#include <server_core/ServerDatabase.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server/ServerSessionManager.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerConstants.hpp>


#include <session/SessionConstants.hpp>
#include <session/SessionWorkspaces.hpp>
#include <session/SessionRoute.hpp>

#include "Common.hpp"
#include "Config.hpp"
#include "NodeStatus.hpp"
#include "NodeSelector.hpp"
#include "SessionProxy.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {
  
namespace {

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
}

void proxyFailed(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   http::Response response;
   response.setError(http::status::BadGateway,
                     "Unable to reach RStudio Server");
   ptrConnection->writeResponse(response);
}

void handleSelectNodes(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      std::vector<Node> nodes)
{
   if (nodes.size() > 0)
   {
      bool fromCookie = false;

      // If we already have a route cookie and are balancing a new session launch that's not workspace
      // it means a workspace has already been balanced onto a node for this user.
      // We need all sessions for the same user to be on the same server as
      // there is right now only a single route cookie, shared by all sessions
      Node route = connectionRoute(ptrConnection);
      if (!route.empty())
      {
         // If this is the first request, with no sessions running for a user, ignore the route cookie so we pick a new server based on sessions
         if (ptrConnection->request().uri() == kWorkspacesPath kWorkspacesDefaultSessionScope)
         {
            if (log::isLogLevel(log::LogLevel::DEBUG))
               LOG_DEBUG_MESSAGE("Ignoring route cookie: " + route.toString() + " for workspaces default session");
         }
         // If the route cookie is in the list of online nodes, make it be the priority node to keep all of a users sessions on one node
         else if (std::find(nodes.begin(), nodes.end(), route) != nodes.end())
         {
            if (log::isLogLevel(log::LogLevel::DEBUG))
               LOG_DEBUG_MESSAGE("Overriding balanced node selection with route cookie: " + route.toString());
            fromCookie = true;
            std::vector<Node> newNodes;
            newNodes.push_back(route);
            BOOST_FOREACH(const Node& node, nodes)
            {
               if (node != route)
                  newNodes.push_back(node);
            }
            nodes = newNodes;
         }
         else
            LOG_WARNING_MESSAGE("Ignoring session route cookie: " + route.toString() + " not found in list of online nodes");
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

         LOG_DEBUG_MESSAGE("Start load balanced request with node list: " + nodesOut.str() + " for: " + ptrConnection->request().uri());
      }

      SessionProxy::start(nodes,
                          ptrConnection,
                          core::http::Headers(),
                          boost::bind(proxyFailed, ptrConnection));
   }
   else
   {
      DIAGNOSTICS("Unable to find any nodes to proxy to",
                  ptrConnection->request().uri());

      proxyFailed(ptrConnection);
   }
}

void handleNodeStatus(
      const r_util::SessionContext& context,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      std::vector<NodeStatus> nodeStatus)
{
   selectNodes(context,
               nodeStatus,
               boost::bind(handleSelectNodes, ptrConnection, _1));
}

void existingSessionFailed(
      const r_util::SessionContext& context,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   DIAGNOSTICS("Unable to locate session",
               ptrConnection->request().uri(),
               context);

   // discover the current status of all of the nodes
   nodeStatus(ptrConnection->ioService(),
              boost::bind(handleNodeStatus, context, ptrConnection, _1));
}

bool proxyFilter(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                 const core::r_util::SessionContext& context,
                 const session_proxy::ClientHandler& clientHandler)
{
   // leave the request alone if it came from us
   std::string via = ptrConnection->request().headerValue(kViaHeader);
   if (boost::algorithm::contains(via, kViaHeaderValue))
      return false;

   // otherwise we need to proxy it...

   std::vector<Node> nodes;
   core::http::Headers headers;

   // check to see if the host node has been specified already
   std::string hostNode = ptrConnection->request().queryParamValue("host_node");
   if (!hostNode.empty())
   {
      if (!config().isValidNode(hostNode))
      {
         LOG_WARNING_MESSAGE("Warning host_node query param that's not in load-balancer nodes list: " + hostNode);

         // TODO: can we just ignore these?
         //hostNode = std::string();
      }
   }

   bool fromCookie = false;
   if (hostNode.empty())
   {
      // no node specified;  look for a route hint
      Node route = connectionRoute(ptrConnection);

      fromCookie = !route.empty();

      // get the list of nodes (with route ordered first)
      nodes = config().nodes(route);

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

      LOG_DEBUG_MESSAGE("Start load balanced request with node list: " + nodesOut.str() + " for: " + ptrConnection->request().uri());
   }


   // try to proxy to an existing R session on one of the nodes
   SessionProxy::start(
      nodes,
      ptrConnection,
      headers,
      boost::bind(existingSessionFailed, context, ptrConnection),
      clientHandler);

   // true indicates we handled the request
   return true;
}

} // anonymous namespace

bool balanceRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                    const core::r_util::SessionContext& context)
{
   // leave the request alone if it came from us
   std::string via = ptrConnection->request().headerValue(kViaHeader);
   if (boost::algorithm::contains(via, kViaHeaderValue))
   {
      if (log::isLogLevel(log::LogLevel::DEBUG))
         LOG_DEBUG_MESSAGE("Request already balanced to this host for: " + ptrConnection->request().uri());
      return false;
   }

   nodeStatus(ptrConnection->ioService(),
              boost::bind(handleNodeStatus, context, ptrConnection, _1));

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
   return core::system::xdg::systemConfigFile(kLoadBalancerConfig).exists();
}

bool reloadConfiguration()
{
   LOG_INFO_MESSAGE("Reloading load-balancer configuration...");

   Error error = config().read();
   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to reload load-balancer configuration");
      LOG_ERROR(error);
   }
   else
   {
      LOG_INFO_MESSAGE("Successfully reloaded load-balancer configuration");
   }

   return !static_cast<bool>(error);
}

Error initialize()
{
   // read the current load balancing configuration
   Error error = config().read();
   if (error)
      return error;

   // if we have a configuration then install the filters and handlers
   // required to implement load-balancing
   if (config().isActive())
   {
      if (server_core::database::getConnection()->driver() != database::Driver::Postgresql)
      {
         return systemError(
           boost::system::errc::not_supported,
           "Load balancer configuration error: You must connect to a PostgreSQL "
           "database when load balancing is enabled. See https://www.rstudio.org/links/rsp_upgrade_database "
           "for more information.",
           ERROR_LOCATION);
      }

      // set the proxy filter (this is what enables us to get in front
      // of all http requests that try to communicate with R sessions)
      server::session_proxy::setProxyFilter(proxyFilter);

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
   }

   return Success();
}



} // namespace load_balancer
} // namespace server
} // namespace rstudio
