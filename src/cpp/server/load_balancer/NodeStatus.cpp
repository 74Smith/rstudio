/*
 * NodeStatus.cpp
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

#include "NodeStatus.hpp"

#include <sstream>

#include <boost/bind.hpp>
#include <boost/utility.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/enable_shared_from_this.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/PosixSystem.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/JsonRpc.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "Config.hpp"
#include "TcpIpClients.hpp"

using namespace core;

namespace server {
namespace load_balancer {

namespace {

class NodeStatusCollector :
         boost::noncopyable,
         public boost::enable_shared_from_this<NodeStatusCollector>
{
public:
   static void start(boost::asio::io_service& ioService,
                     NodeStatusHandler handler)
   {
      boost::shared_ptr<NodeStatusCollector> pCollector(
                                new NodeStatusCollector(ioService, handler));
      pCollector->tryNextNode();
   }
private:
   NodeStatusCollector(boost::asio::io_service& ioService,
                       NodeStatusHandler handler)
      : ioService_(ioService), handler_(handler)
   {
      nodes_ = config().nodes();
   }

   void tryNextNode()
   {
      if (!nodes_.empty())
      {
         Node node = nodes_.front();
         nodes_.erase(nodes_.begin());

         if (getServerBoolOption(kSslEnabled))
            sendNodeStatusRequest<TcpIpProxyAsyncClientSsl>(node);
         else
            sendNodeStatusRequest<TcpIpProxyAsyncClient>(node);
      }
      else
      {
         handler_(nodeStatus_);
      }
   }

   template<typename ClientType>
   void sendNodeStatusRequest(const Node& node)
   {
      http::Request request;
      request.setMethod("GET");
      request.setUri(kNodeStatusPath);
      request.setHost(node.toString());
      request.setHeader("Accept", "application/json");
      request.setHeader("Connection", "close");

      boost::shared_ptr<ClientType> pClient(
               new ClientType(ioService_, node.address, node.port));
      pClient->request().assign(request);
      pClient->execute(
        boost::bind(&NodeStatusCollector::responseHandler,
                    NodeStatusCollector::shared_from_this(),
                    node, _1),
        boost::bind(&NodeStatusCollector::errorHandler,
                    NodeStatusCollector::shared_from_this(),
                    node, _1));
   }

   void responseHandler(Node node, const core::http::Response& response)
   {
      if (response.statusCode() == http::status::Ok)
      {
         NodeStatus nodeStatus;
         Error error = parseNodeStatus(node, response.body(), &nodeStatus);
         if (error)
            logError(node, error);
         else
            nodeStatus_.push_back(nodeStatus);
      }
      else if (response.statusCode() == http::status::ServiceUnavailable)
      {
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

      tryNextNode();
   }

   void errorHandler(Node node, const core::Error& error)
   {
      logError(node, error);

      nodeStatus_.push_back(NodeStatus::unreachable(node));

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
      if (!json::parse(str, &statusJson) ||
          !json::isType<json::Object>(statusJson))
      {
         return systemError(boost::system::errc::protocol_error,
                            "Invalid json: " + str,
                            ERROR_LOCATION);
      }

      // node is reachable and online
      pStatus->node = node;
      pStatus->reachable = true;
      pStatus->online = true;

      // read the rest of the node status from the json
      return json::readObject(statusJson.get_obj(),
                              "cores", &(pStatus->cores),
                              "load1", &(pStatus->load1),
                              "load5", &(pStatus->load5),
                              "load15", &(pStatus->load15),
                              "sessions", &(pStatus->sessions));
   }

private:
   std::vector<NodeStatus> nodeStatus_;
   boost::asio::io_service& ioService_;
   std::vector<Node> nodes_;
   NodeStatusHandler handler_;
};

} // anonymous namespace

std::ostream& operator<<(std::ostream& os, const NodeStatus& status)
{
   os << "Node: " << status.node.toString()
      << " (" << (status.reachable ? "reachable" : "unreachable") << ", "
      << (status.online ? "online" : "offline") << ")" << std::endl;

   os << "Load1: " << status.load1 << ", Load5: " << status.load5 << ", "
      << "Load15: " << status.load15 << ", Sessions: " << status.sessions
      << std::endl;

   return os;
}

void nodeStatus(boost::asio::io_service& ioService, NodeStatusHandler handler)
{
   NodeStatusCollector::start(ioService, handler);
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
   std::vector<PidType> pids;
   error = core::system::pidof("rsession", &pids);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // create json for node status
   json::Object nodeStatus;
   nodeStatus["cores"] = safe_convert::numberTo<int>(sysInfo.cores, 1);
   nodeStatus["load1"] = sysInfo.load1;
   nodeStatus["load5"] = sysInfo.load5;
   nodeStatus["load15"] = sysInfo.load15;
   nodeStatus["sessions"] = safe_convert::numberTo<int>(pids.size(), 0);

   // write it
   std::stringstream ostr;
   json::writeFormatted(nodeStatus, ostr);
   pResponse->setContentType("application/json");
   pResponse->setBody(ostr.str());
}

} // namespace load_balancer
} // namespace server
