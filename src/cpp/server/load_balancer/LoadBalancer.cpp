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
#include <session/SessionRoute.hpp>

#include "Common.hpp"
#include "Config.hpp"
#include "NodeStatus.hpp"
#include "NodeSelector.hpp"
#include "SessionProxy.hpp"
#include "../ServerSessionRpc.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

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
   if (hostNode.empty())
   {
      // no node specified;  look for a route hint
      Node route = connectionRoute(ptrConnection);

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
      return false;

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

void getAllNodes(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   boost::shared_ptr<IConnection> dbConnection;
   json::Array nodes;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5), &dbConnection))
   {
      LOG_ERROR_MESSAGE("Could not get nodes -"
                        "timed out while attempting to get database dbConnection");
   }
   else
   {
      Rowset rows;
      Query query = dbConnection->query("SELECT * FROM nodes");
      Error error = dbConnection->execute(query, rows);
      if (error)
      {
         error.addProperty("description",
                           "Could not get nodes due to database error");
         LOG_ERROR(error);
      }
   
      for (RowsetIterator it = rows.begin(); it != rows.end(); ++it)
      {
         // host, port, last_seen, status
         Row& row = *it;
         std::string host = row.get<std::string>("host");
         std::string port = std::to_string(row.get<int>("port"));
         std::string last_seen = row.get<std::string>("last_seen");
         std::string status = row.get<std::string>("status");
   
         json::Object node;
         node["host"] = host;
         node["port"] = port;
         node["last_seen"] = last_seen;
         node["status"] = status;
         nodes.push_back(node);
      }
   }
   json::JsonRpcResponse response;
   response.setResult(nodes);

   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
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

   session_rpc::addHandler("/all-nodes",
                           boost::bind(getAllNodes, _2));
   return Success();
}



} // namespace load_balancer
} // namespace server
} // namespace rstudio
