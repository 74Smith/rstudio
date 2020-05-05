/*
 * PluginFixture.hpp
 *
 * Copyright (C) 2017-18 by RStudio, PBC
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

#ifndef LAUNCHER_TESTS_PLUGIN_FIXTURE_HPP
#define LAUNCHER_TESTS_PLUGIN_FIXTURE_HPP

#include <boost/foreach.hpp>

#include <core/json/JsonRpc.hpp>

#include <launcher/plugins/PluginHeartbeatTimer.hpp>
#include <launcher/plugins/PluginMessageHandler.hpp>
#include <launcher/plugins/PluginRequest.hpp>

#include "MemoryAsioChildProcess.hpp"
#include "IoServiceFixture.hpp"

namespace rstudio {
namespace job_launcher {
namespace plugins {

struct PluginFixture
{
   boost::shared_ptr<core::system::IAsioAsyncChildProcess>
   childProcFactory(boost::asio::io_service& ioService, const std::string& exePath)
   {
      // we use our own IO service to make sure we are immune to destruction order issues
      childProc = boost::shared_ptr<core::system::IAsioAsyncChildProcess>(
               new MemoryAsioChildProcess(ioServiceFixture.ioService, boost::bind(&PluginFixture::onChildInput, this, _1)));

      // start heartbeating every second to make sure the plugin is happy
      if (heartbeat)
      {
         heartbeatTimer.reset(
                  new PluginHeartbeatTimer(ioServiceFixture.ioService, 1,
                                           boost::bind(&PluginFixture::onHeartbeatTimeout, this)));
         heartbeatTimer->start();
      }

      return childProc;
   }

   void onHeartbeatTimeout()
   {
      sendHeartbeat();
   }

   void sendHeartbeat()
   {
      std::string heartbeat = "{\"messageType\":0,\"requestId\":0,\"responseId\":0}";
      std::string payload = PluginMessageHandler::formatMessage(heartbeat);
      boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
   }

   void onChildInput(const std::string& input)
   {
      size_t messageSize = boost::asio::detail::socket_ops::network_to_host_long(
               *reinterpret_cast<const size_t*>(input.c_str()));

      REQUIRE(messageSize == (input.size() - PluginMessageHandler::MESSAGE_HEADER_SIZE));

      std::string message = input.substr(PluginMessageHandler::MESSAGE_HEADER_SIZE);
      json::Value val;
      bool successfulParse = true;
      if (val.parse(message) || !val.isObject())
      {
         successfulParse = false;
      }

      REQUIRE(successfulParse);

      const json::Object& request = val.getObject();

      uint64_t requestId = 0;
      int requestType = 0;
      json::readObject(request,
                       "requestId", requestId,
                       "messageType", requestType);

      ++messagesReceived;

      if (requestType == RequestType::BootstrapRequest)
      {
         if (messagesReceived > 1 && !successfulRestart)
            return;

         // send the bootstrap response
         std::string payload;
         if (bootstrapResponse.empty())
         {
            BootstrapResponse response(0,0);
            payload = PluginMessageHandler::formatMessage(response.data.write());
         }
         else
         {
            payload = PluginMessageHandler::formatMessage(bootstrapResponse);
         }

         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
      else if (requestType == RequestType::Heartbeat && heartbeat)
      {
         sendHeartbeat();
      }
      else if (requestType == RequestType::JobStateRequest && !jobStateResponse.empty())
      {
         std::string payload = PluginMessageHandler::formatMessage(jobStateResponse);
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
      else if (requestType == RequestType::JobStatusRequest && !jobStatusResponse.empty())
      {
         if (isStreamCancel(request))
         {
            receivedCancellation = true;
            return;
         }

         std::string payload = PluginMessageHandler::formatMessage(jobStatusResponse);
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
            buffer += PluginMessageHandler::formatMessage(response);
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
            buffer += PluginMessageHandler::formatMessage(response);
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
            buffer += PluginMessageHandler::formatMessage(response);
         }
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(buffer);
      }
      else if (requestType == RequestType::ClusterInfoRequest)
      {
         // update the request and response ids
         json::Value responseVal;
         REQUIRE(!responseVal.parse(clusterInfoResponse));
         responseVal.getObject()["requestId"] = requestId;
         responseVal.getObject()["responseId"] = messagesReceived;

         std::string payload = PluginMessageHandler::formatMessage(responseVal.write());
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
   }

   boost::shared_ptr<core::system::IAsioAsyncChildProcess> childProc;
   ChildProcFactory factory;

   std::string clusterInfoResponse;
   std::string bootstrapResponse;
   bool heartbeat;
   int messagesReceived;
   bool successfulRestart;
   bool receivedCancellation;

   std::string jobStateResponse;
   std::string jobStatusResponse;
   std::vector<std::string> jobStatusResponses;
   std::vector<std::string> jobResourceUtilResponses;
   std::vector<std::string> jobOutputResponses;

   IoServiceFixture ioServiceFixture;

   boost::shared_ptr<PluginHeartbeatTimer> heartbeatTimer;

   bool isStreamCancel(const json::Object& request)
   {
      bool cancel = false;
      Error error = json::readObject(request, "cancel", cancel);
      return error ? false : cancel;
   }

   PluginFixture(const std::string& clusterInfoResponse = "{\"messageType\":8,\"requestId\":0, \"responseId\":1000}",
                 bool hb = true) :
      factory(boost::bind(&PluginFixture::childProcFactory, this, _1, _2)),
      clusterInfoResponse(clusterInfoResponse), heartbeat(hb), messagesReceived(0), successfulRestart(true),
      receivedCancellation(false)
   {
   }
};

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_TESTS_PLUGIN_FIXTURE_HPP
