/*
 * PluginFixture.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_TESTS_PLUGIN_FIXTURE_HPP
#define SPAWNER_TESTS_PLUGIN_FIXTURE_HPP

#include <boost/foreach.hpp>

#include <core/json/JsonRpc.hpp>

#include <spawner/plugins/PluginMessageHandler.hpp>
#include <spawner/plugins/PluginRequest.hpp>

#include "MemoryAsioChildProcess.hpp"

namespace rstudio {
namespace spawner {
namespace plugins {

struct PluginFixture
{
   boost::shared_ptr<core::system::IAsioAsyncChildProcess>
   childProcFactory(boost::asio::io_service& ioService, const std::string& exePath)
   {
      childProc = boost::shared_ptr<core::system::IAsioAsyncChildProcess>(
               new MemoryAsioChildProcess(ioService, boost::bind(&PluginFixture::onChildInput, this, _1)));
      return childProc;
   }

   void onChildInput(const std::string& input)
   {
      size_t messageSize = boost::asio::detail::socket_ops::network_to_host_long(
               *reinterpret_cast<const size_t*>(input.c_str()));

      REQUIRE(messageSize == (input.size() - PluginMessageHandler::MESSAGE_HEADER_SIZE));

      std::string message = input.substr(PluginMessageHandler::MESSAGE_HEADER_SIZE);
      json::Value val;
      bool successfulParse = true;
      if (!json::parse(message, &val) || (val.type() != json::ObjectType))
      {
         successfulParse = false;
      }

      REQUIRE(successfulParse);

      json::Object request = val.get_obj();

      int type = 0;
      json::readObject(request, "type", &type);
      RequestType requestType = static_cast<RequestType>(type);

      ++messagesReceived;

      if (requestType == RequestType::ClusterInfoRequest)
      {
         if (messagesReceived > 1 && !successfulRestart)
            return;

         // send the cluster info response
         std::string payload;
         size_t size = boost::asio::detail::socket_ops::host_to_network_long(clusterInfoResponse.size());
         payload.append(reinterpret_cast<char*>(&size), PluginMessageHandler::MESSAGE_HEADER_SIZE);
         payload += clusterInfoResponse;
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
      else if (requestType == RequestType::Heartbeat && heartbeat)
      {
         // send a heartbeat
         std::string heartbeat = "{\"type\":0,\"requestId\":0,\"responseId\":0}";
         std::string payload;
         size_t size = boost::asio::detail::socket_ops::host_to_network_long(heartbeat.size());
         payload.append(reinterpret_cast<char*>(&size), PluginMessageHandler::MESSAGE_HEADER_SIZE);
         payload += heartbeat;
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
      else if (requestType == RequestType::JobStateRequest && !jobStateResponse.empty())
      {
         std::string payload;
         size_t size = boost::asio::detail::socket_ops::host_to_network_long(jobStateResponse.size());
         payload.append(reinterpret_cast<char*>(&size), PluginMessageHandler::MESSAGE_HEADER_SIZE);
         payload += jobStateResponse;
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
      else if (requestType == RequestType::JobStatusRequest && !jobStatusResponse.empty())
      {
         if (isStreamCancel(request))
         {
            receivedCancellation = true;
            return;
         }

         std::string payload;
         size_t size = boost::asio::detail::socket_ops::host_to_network_long(jobStatusResponse.size());
         payload.append(reinterpret_cast<char*>(&size), PluginMessageHandler::MESSAGE_HEADER_SIZE);
         payload += jobStatusResponse;
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
      else if (requestType == RequestType::JobStatusRequest && !jobStatusResponses.empty())
      {
         if (isStreamCancel(request))
         {
            receivedCancellation = true;
            return;
         }

         std::string buffer;
         BOOST_FOREACH(const std::string& response, jobStatusResponses)
         {
            std::string payload;
            size_t size = boost::asio::detail::socket_ops::host_to_network_long(response.size());
            payload.append(reinterpret_cast<char*>(&size), PluginMessageHandler::MESSAGE_HEADER_SIZE);
            payload += response;
            buffer += payload;
         }
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(buffer);
      }
      else if (requestType == RequestType::JobResourceUtilizationRequest && !jobResourceUtilResponses.empty())
      {
         if (isStreamCancel(request))
         {
            receivedCancellation = true;
            return;
         }

         std::string buffer;
         BOOST_FOREACH(const std::string& response, jobResourceUtilResponses)
         {
            std::string payload;
            size_t size = boost::asio::detail::socket_ops::host_to_network_long(response.size());
            payload.append(reinterpret_cast<char*>(&size), PluginMessageHandler::MESSAGE_HEADER_SIZE);
            payload += response;
            buffer += payload;
         }
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(buffer);
      }
      else if (requestType == RequestType::JobOutputRequest && !jobOutputResponses.empty())
      {
         if (isStreamCancel(request))
         {
            receivedCancellation = true;
            return;
         }

         std::string buffer;
         BOOST_FOREACH(const std::string& response, jobOutputResponses)
         {
            std::string payload;
            size_t size = boost::asio::detail::socket_ops::host_to_network_long(response.size());
            payload.append(reinterpret_cast<char*>(&size), PluginMessageHandler::MESSAGE_HEADER_SIZE);
            payload += response;
            buffer += payload;
         }
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(buffer);
      }
   }

   boost::shared_ptr<core::system::IAsioAsyncChildProcess> childProc;
   ChildProcFactory factory;

   std::string clusterInfoResponse;
   bool heartbeat;
   int messagesReceived;
   bool successfulRestart;
   bool receivedCancellation;

   std::string jobStateResponse;
   std::string jobStatusResponse;
   std::vector<std::string> jobStatusResponses;
   std::vector<std::string> jobResourceUtilResponses;
   std::vector<std::string> jobOutputResponses;

   bool isStreamCancel(json::Object& request)
   {
      bool cancel = false;
      Error error = json::readObject(request, "cancel", &cancel);
      return error ? false : cancel;
   }

   PluginFixture(const std::string& response = "{\"type\":1,\"requestId\":0, \"responseId\":0}",
                 bool hb = true) :
      factory(boost::bind(&PluginFixture::childProcFactory, this, _1, _2)),
      clusterInfoResponse(response), heartbeat(hb), messagesReceived(0), successfulRestart(true),
      receivedCancellation(false)
   {
   }
};

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_TESTS_PLUGIN_FIXTURE_HPP
