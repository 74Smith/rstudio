/*
 * PluginTests.cpp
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

#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/Thread.hpp>

#include <spawner/plugins/Plugin.hpp>
#include <tests/TestThat.hpp>

#include "IoServiceFixture.hpp"
#include "MemoryAsioChildProcess.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace spawner {
namespace plugins {

struct BootstrapFixture
{
   boost::shared_ptr<core::system::IAsioAsyncChildProcess> childProc;
   ChildProcFactory factory =
         [this](boost::asio::io_service& ioService, const std::string& exePath)
   {
     childProc = boost::shared_ptr<core::system::IAsioAsyncChildProcess>(
              new MemoryAsioChildProcess(ioService, onChildInput));
     return childProc;
   };

   boost::function<void(const std::string& input)> onChildInput =
         [this](const std::string& input)
   {
      // ensure that we have received a proper bootstrap (cluster info) request
      size_t messageSize = boost::asio::detail::socket_ops::network_to_host_long(
               *reinterpret_cast<const size_t*>(input.c_str()));
      REQUIRE(messageSize == input.size() - 4);

      std::string message = input.substr(4);
      json::Value val;
      bool successfulParse = true;
      if (!json::parse(message, &val) || (val.type() != json::ObjectType))
      {
         successfulParse = false;
      }

      REQUIRE(successfulParse);

      messagesReceived += 1;
      if (messagesReceived == 1)
      {
         // send the cluster info response
         std::string payload;
         size_t size = boost::asio::detail::socket_ops::host_to_network_long(clusterInfoResponse.size());
         payload.append(reinterpret_cast<char*>(&size), 4);
         payload += clusterInfoResponse;
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
      else if (heartbeat)
      {
         // send a heartbeat
         std::string heartbeat = "{\"type\":0,\"requestId\":0,\"responseId\":0}";
         std::string payload;
         size_t size = boost::asio::detail::socket_ops::host_to_network_long(heartbeat.size());
         payload.append(reinterpret_cast<char*>(&size), 4);
         payload += heartbeat;
         boost::static_pointer_cast<MemoryAsioChildProcess>(childProc)->writeStdout(payload);
      }
   };

   std::string clusterInfoResponse;
   bool heartbeat;
   int messagesReceived;

   BootstrapFixture(const std::string& response, bool hb = false) :
      clusterInfoResponse(response), heartbeat(hb), messagesReceived(0)
   {
   }
};

context("PluginTests")
{
   test_that("Plugin fails to initialize when passed invalid plugin path")
   {
      IoServiceFixture fixture;
      boost::shared_ptr<Cluster> cluster(
               new Cluster("Non-existent", "Fake Cluster", "/tmp/23532afjasf/non-existent"));
      PluginCallbacks callbacks;

      Plugin plugin(fixture.ioService, cluster, callbacks);
      Error error = plugin.start();
      REQUIRE(error);
   }

   test_that("Plugin bootstraps successfully")
   {
      IoServiceFixture fixture;

      // create cluster info response and fixture
      std::string clusterInfoType = safe_convert::numberToString(
               static_cast<int>(ResponseType::ClusterInfoResponse));
      std::string clusterInfoResponse = "{\"type\":" + clusterInfoType +
                                        ",\"requestId\":0, \"responseId\":0}";
      BootstrapFixture bsFixture(clusterInfoResponse);

      boost::shared_ptr<Cluster> cluster(new Cluster("Non-existent", "Fake Cluster", "/tmp"));
      PluginCallbacks callbacks;

      Plugin plugin(fixture.ioService, cluster, callbacks, bsFixture.factory, 5, 5, 3);

      // start the plugin to begin bootstrapping
      Error error = plugin.start();
      REQUIRE_FALSE(error);

      REQUIRE_FALSE(plugin.stop());
   }

   test_that("Plugin fails to bootstrap if no response received")
   {
      IoServiceFixture fixture;
      boost::shared_ptr<Cluster> cluster(new Cluster("Non-existent", "Fake Cluster", "/tmp"));
      PluginCallbacks callbacks;

      boost::shared_ptr<core::system::IAsioAsyncChildProcess> childProc;

      ChildProcFactory factory =
            [&childProc](boost::asio::io_service& ioService, const std::string& exePath)
      {
        childProc = boost::shared_ptr<core::system::IAsioAsyncChildProcess>(
                 new MemoryAsioChildProcess(ioService));
        return childProc;
      };

      Plugin plugin(fixture.ioService, cluster, callbacks, factory, 1, 1, 3);

      // start the plugin to begin bootstrapping
      Error error = plugin.start();
      REQUIRE(error);
   }

   test_that("Plugin bootstrap fails if invalid message received")
   {
      IoServiceFixture fixture;

      // create cluster info response and fixture
      std::string clusterInfoType = safe_convert::numberToString(
               static_cast<int>(ResponseType::ClusterInfoResponse));
      std::string clusterInfoResponse = "{\"unknown_variable\":" + clusterInfoType +
                                        ",\"requestId\":0, \"responseId\":0}";
      BootstrapFixture bsFixture(clusterInfoResponse);

      boost::shared_ptr<Cluster> cluster(new Cluster("Non-existent", "Fake Cluster", "/tmp"));
      PluginCallbacks callbacks;

      Plugin plugin(fixture.ioService, cluster, callbacks, bsFixture.factory, 5, 5, 3);

      // start the plugin to begin bootstrapping
      Error error = plugin.start();
      REQUIRE(error);
   }

   test_that("Plugin invokes missed heartbeat handler if no heartbeats are received")
   {
      IoServiceFixture fixture;

      // create cluster info response and fixture
      std::string clusterInfoType = safe_convert::numberToString(
               static_cast<int>(ResponseType::ClusterInfoResponse));
      std::string clusterInfoResponse = "{\"type\":" + clusterInfoType +
                                        ",\"requestId\":0, \"responseId\":0}";
      BootstrapFixture bsFixture(clusterInfoResponse);

      boost::shared_ptr<Cluster> cluster(new Cluster("Non-existent", "Fake Cluster", "/tmp"));

      bool callbackInvoked = false;
      boost::mutex mutex;
      boost::condition_variable condition;

      PluginCallbacks callbacks;
      callbacks.onMissedHeartbeats = [&]()
      {
         LOCK_MUTEX(mutex)
         {
            callbackInvoked = true;
            condition.notify_all();
         }
         END_LOCK_MUTEX
      };

      Plugin plugin(fixture.ioService, cluster, callbacks, bsFixture.factory, 1, 1, 3);

      // start the plugin to begin bootstrapping
      Error error = plugin.start();
      REQUIRE_FALSE(error);

      // don't send any heartbeats by simply waiting
      boost::unique_lock<boost::mutex> lock(mutex);
      bool timedOut = !condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5));

      CHECK(!timedOut);
      CHECK(callbackInvoked);

      REQUIRE_FALSE(plugin.stop());
   }

   test_that("Plugin never invokes missed heartbeat handler if heartbeats are flowing")
   {
      IoServiceFixture fixture;

      // create cluster info response and fixture
      std::string clusterInfoType = safe_convert::numberToString(
               static_cast<int>(ResponseType::ClusterInfoResponse));
      std::string clusterInfoResponse = "{\"type\":" + clusterInfoType +
                                        ",\"requestId\":0, \"responseId\":0}";
      BootstrapFixture bsFixture(clusterInfoResponse, true);

      boost::shared_ptr<Cluster> cluster(new Cluster("Non-existent", "Fake Cluster", "/tmp"));

      bool callbackInvoked = false;
      boost::mutex mutex;
      boost::condition_variable condition;

      PluginCallbacks callbacks;
      callbacks.onMissedHeartbeats = [&]()
      {
         LOCK_MUTEX(mutex)
         {
            callbackInvoked = true;
            condition.notify_all();
         }
         END_LOCK_MUTEX
      };

      Plugin plugin(fixture.ioService, cluster, callbacks, bsFixture.factory, 1, 1, 3);

      // start the plugin to begin bootstrapping
      Error error = plugin.start();
      REQUIRE_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      bool timedOut = !condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5));

      CHECK(timedOut);
      CHECK(!callbackInvoked);

      REQUIRE_FALSE(plugin.stop());
   }
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
