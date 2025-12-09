/*
 * NodeStatus.cpp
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

#include "NodeStatus.hpp"

#include <sstream>

#include <boost/bind/bind.hpp>
#include <boost/foreach.hpp>
#include <boost/utility.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/enable_shared_from_this.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>

#include <core/system/System.hpp>
#include <core/system/PosixSystem.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/JsonRpc.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include <server/load_balancer/Config.hpp>
#include "Common.hpp"
#include "LoadBalancer.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace load_balancer {

namespace {

class NodeStatusCollector :
         boost::noncopyable,
         public boost::enable_shared_from_this<NodeStatusCollector>
{
public:
   static void start(boost::asio::io_context& ioContext,
                     NodeStatusHandler handler,
                     bool excludeMissingCheckIn)
   {
      boost::shared_ptr<NodeStatusCollector> pCollector(
                                new NodeStatusCollector(ioContext, handler, excludeMissingCheckIn));
      pCollector->tryNextNode();
   }
private:
   NodeStatusCollector(boost::asio::io_context& ioContext,
                       NodeStatusHandler handler,
                       bool excludeMissingCheckIn)
      : ioContext_(ioContext), handler_(handler)
   {
      nodes_ = config().onlineNodes(excludeMissingCheckIn);
   }

   void tryNextNode()
   {
      if (!nodes_.empty())
      {
         Node node = nodes_.front();
         nodes_.erase(nodes_.begin());

         http::Request request;
         request.setMethod("GET");
         request.setUri(kNodeStatusPath);
         request.setHost(node.toString());
         request.setHeader("Accept", "application/json");
         request.setHeader("Connection", "close");

         LOG_DEBUG_MESSAGE("- Checking node status for: " + node.toString());

         sendRequest(ioContext_,
                     node,
                     request,
                     core::http::Headers(),
                     boost::bind(&NodeStatusCollector::responseHandler,
                                 NodeStatusCollector::shared_from_this(),
                                 node, _1),
                     boost::bind(&NodeStatusCollector::errorHandler,
                                 NodeStatusCollector::shared_from_this(),
                                 node, _1),
                     boost::shared_ptr<core::http::AsyncConnection>(),
                     session_proxy::ClientHandler(),
                     config().connectionTimeout());
      }
      else
      {
         handler_(nodeStatus_);
      }
   }

   void responseHandler(Node node, const core::http::Response& response)
   {
      try
      {
         if (response.statusCode() == http::status::Ok)
         {
            NodeStatus nodeStatus;
            Error error = parseNodeStatus(node, response.body(), &nodeStatus);
            if (error)
            {
               logError(node, error);
               nodeStatus_.push_back(NodeStatus::unreachable(node));
            }
            else
            {
               LOG_DEBUG_MESSAGE("--- Node status result for: " + node.toString() + ": " + (nodeStatus.online ? "online" : "offline"));
               nodeStatus_.push_back(nodeStatus);
            }
         }
         else if (response.statusCode() == http::status::ServiceUnavailable)
         {
            LOG_DEBUG_MESSAGE("Node status returns service unavailable for: " + node.toString());
            nodeStatus_.push_back(NodeStatus::offline(node));
         }
         else
         {
            Error error = systemError(
                boost::system::errc::protocol_error,
                "Unexpected http status: " +
                safe_convert::numberToString(response.statusCode()),
                ERROR_LOCATION);
            logError(node, error);

            nodeStatus_.push_back(NodeStatus::unreachable(node));
         }
      }
      CATCH_UNEXPECTED_EXCEPTION

      tryNextNode();
   }

   void errorHandler(Node node, const core::Error& error)
   {
      try
      {
         if (!http::isConnectionUnavailableError(error))
            logError(node, error);
         else
            LOG_DEBUG_MESSAGE("Unavailable connection for load balanced node: " + node.toString() + ": " + error.asString());
         nodeStatus_.push_back(NodeStatus::unreachable(node));
      }
      CATCH_UNEXPECTED_EXCEPTION

      tryNextNode();
   }

   void logError(const Node& node, const Error& error)
   {
      Error errorWithNode = error;
      errorWithNode.addProperty("node", node.toString());
      LOG_ERROR(error);
   }

   Error parseNodeStatus(const Node& node,
                         const std::string& str,
                         NodeStatus* pStatus)
   {
      // parse the json
      json::Value statusJson;
      if (statusJson.parse(str) ||
          !json::isType<json::Object>(statusJson))
      {
         return systemError(boost::system::errc::protocol_error,
                            "Invalid json: " + str,
                            ERROR_LOCATION);
      }

      // node is reachable and online
      pStatus->node = node;
      pStatus->reachable = true;

      // read the rest of the node status from the json
      json::Array sessionsJson;
      Error error = json::readObject(statusJson.getObject(),
                              "online", pStatus->online,
                              "cores", pStatus->cores,
                              "load1", pStatus->load1,
                              "load5", pStatus->load5,
                              "load15", pStatus->load15,
                              "sessions", sessionsJson);
      if (error)
         return error;

      for (const json::Value& valueJson: sessionsJson)
      {
         if (!json::isType<json::Object>(valueJson))
         {
            LOG_ERROR_MESSAGE("sessions was not a json array");
            continue;
         }

         NodeSessionInfo pi;
         const json::Object& sessionJson = valueJson.getObject();
         Error error = json::readObject(sessionJson,
                                        "pid", pi.pid,
                                        "username", pi.username);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }

         // optional
         json::readObject(sessionJson, "type", pi.type);

         pStatus->sessions.push_back(pi);
      }

      return Success();

   }

private:
   std::vector<NodeStatus> nodeStatus_;
   boost::asio::io_context& ioContext_;
   std::vector<Node> nodes_;
   NodeStatusHandler handler_;
};

const static std::string SESSION_SUFFIX = "-session-run";

bool endsWith(const std::string& str, const std::string& suffix)
{
   return str.size() >= suffix.size() && std::equal(suffix.rbegin(), suffix.rend(), str.rbegin());
}

std::string sessionProcessName(const core::system::ProcessInfo& pinfo)
{
   if (pinfo.exe == "rworkspaces" || pinfo.exe == "rsession")
      return pinfo.exe;

   if (pinfo.exe == "bash" && pinfo.arguments.size() > 1)
   {
      std::string script = pinfo.arguments[0];
      // Since we match on rsession.exe above skip rsession-run here but allow jupyter-session-run and vscode-session-run to match
      // to consistently match the session we would need to find "node code-server", "python jupyter-lab", "python jupyter-notebook"
      if (endsWith(script, SESSION_SUFFIX) && script != "rsession-run")
      {
         size_t ix = script.find_last_of("/");
         if (ix != std::string::npos)
            script = script.substr(ix+1);
         ix = script.find("-");
         if (ix != std::string::npos)
         {
            std::string sessionName = script.substr(0, ix);
            return sessionName;
         }
      }
   }
   return std::string();
}

void handleStatus(std::vector<NodeStatus> nodes,
                  boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   http::Response& response = ptrConnection->response();
   response.setStatusCode(http::status::Ok);
   response.setNoCacheHeaders();
   response.setContentType("text/plain");

   std::ostringstream ostr;
   BOOST_FOREACH(const NodeStatus& node, nodes)
   {
      ostr << node << std::endl;
   }

   Error error = response.setBody(ostr.str());
   if (error)
      LOG_ERROR(error);

   ptrConnection->writeResponse();
}

void handleJsonStatus(std::vector<NodeStatus> nodeStatusList,
                      boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcResponse response;

   json::Array nodeListJson;
   for (const NodeStatus& nodeStatus : nodeStatusList)
   {
      const Node& node = nodeStatus.node;
      json::Object nodeJson;
      json::Array sessionListJson;
      for (const NodeSessionInfo& session : nodeStatus.sessions)
      {
         json::Object sessionJson;
         sessionJson["type"] = session.type;
         sessionJson["username"] = session.username;
         sessionJson["pid"] = session.pid;
         sessionListJson.push_back(sessionJson);
      }
      nodeJson["id"] = node.id;
      nodeJson["clusterId"] = node.clusterId;
      nodeJson["host"] = node.host;
      nodeJson["ipv4"] = node.ipv4;
      nodeJson["port"] = node.port;
      nodeJson["lastSeen"] = node.lastSeen;
      nodeJson["reachable"] = nodeStatus.reachable;
      nodeJson["online"] = nodeStatus.online;
      nodeJson["cores"] = nodeStatus.cores;
      nodeJson["load1"] = nodeStatus.load1;
      nodeJson["load5"] = nodeStatus.load5;
      nodeJson["load15"] = nodeStatus.load15;
      nodeJson["sessions"] = sessionListJson;
      nodeListJson.push_back(nodeJson);
   }

   json::Object result;
   result["message"] = "Load balancing enabled - local node: " + config().localNode().toString();
   result["balancer"] = config().balancerName();
   result["nodes"] = nodeListJson;

   response.setResult(result);

   json::setJsonRpcResponse(response, &ptrConnection->response());
   ptrConnection->writeResponse();
}

} // anonymous namespace


void nodeStatus(boost::asio::io_context& ioContext, NodeStatusHandler handler, bool excludeMissedCheckIn)
{
   NodeStatusCollector::start(ioContext, handler, excludeMissedCheckIn);
}

bool sessionProcessFilter(const core::system::ProcessInfo& pinfo)
{
   return !sessionProcessName(pinfo).empty();
}

void handleNodeStatusRequest(const http::Request& request,
                             http::Response* pResponse)
{
   // get system info
   core::system::SysInfo sysInfo;
   Error error = core::system::systemInformation(&sysInfo);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // get active sessions
   std::vector<core::system::ProcessInfo> sessions;
   error = core::system::processInfo(std::string(), &sessions, true, sessionProcessFilter, false);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // create array for process info
   json::Array sessionsJson;
   BOOST_FOREACH(core::system::ProcessInfo& session, sessions)
   {
      json::Object sessionJson;
      sessionJson["pid"] = session.pid;
      sessionJson["username"] = session.getUsername();
      sessionJson["type"] = sessionProcessName(session);
      sessionsJson.push_back(sessionJson);
   }

   // create json for node status
   json::Object nodeStatus;
   nodeStatus["online"] = !server::options().serverOffline();
   nodeStatus["cores"] = safe_convert::numberTo<int>(sysInfo.cores, 1);
   nodeStatus["load1"] = sysInfo.load1;
   nodeStatus["load5"] = sysInfo.load5;
   nodeStatus["load15"] = sysInfo.load15;
   nodeStatus["sessions"] = sessionsJson;

   // write it
   pResponse->setContentType("application/json");
   pResponse->setBody(nodeStatus.writeFormatted());
}

void handleStatusRequest(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   nodeStatus(ptrConnection->ioContext(),
              boost::bind(handleStatus, _1, ptrConnection));
}

void handleStatusJsonRequest(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   if (!isLoadBalanced())
   {
      json::JsonRpcResponse response;
      json::Object result;
      result["message"] = "Load balancing is disabled";
      response.setResult(result);

      json::setJsonRpcResponse(response, &ptrConnection->response());
      ptrConnection->writeResponse();

   }
   else
   {
      nodeStatus(ptrConnection->ioContext(),
                 boost::bind(handleJsonStatus, _1, ptrConnection));
   }
}


} // namespace load_balancer
} // namespace server
} // namespace rstudio
