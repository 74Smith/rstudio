/*
 * PluginTests.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#include <launcher/plugins/Plugin.hpp>
#include <tests/TestThat.hpp>

#include "IoServiceFixture.hpp"
#include "MemoryAsioChildProcess.hpp"
#include "PluginFixture.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace plugins {

context("PluginTests")
{
   test_that("Plugin fails to initialize when passed invalid plugin path")
   {
      IoServiceFixture fixture;
      boost::shared_ptr<Cluster> cluster(
               new Cluster("Non-existent", "Fake Cluster", "/tmp/23532afjasf/non-existent"));
      PluginCallbacks callbacks;

      boost::shared_ptr<Plugin> plugin(new Plugin(fixture.ioService, cluster, callbacks));
      Error error = plugin->start();
      REQUIRE(error);
   }

   test_that("Plugin bootstraps successfully")
   {
      IoServiceFixture fixture;

      // create cluster info response and fixture
      std::string clusterInfoType = safe_convert::numberToString(
               ResponseType::ClusterInfoResponse);
      std::string clusterInfoResponse = "{\"messageType\":" + clusterInfoType +
                                        ",\"requestId\":0, \"responseId\":0}";
      PluginFixture pluginFixture(clusterInfoResponse);

      boost::shared_ptr<Cluster> cluster(new Cluster("Non-existent", "Fake Cluster", "/tmp"));
      PluginCallbacks callbacks;

      boost::shared_ptr<Plugin> plugin(new Plugin(fixture.ioService, cluster,
                                                  callbacks, pluginFixture.factory, 5, 5, 5, 3, 24, 512));

      // start the plugin to begin bootstrapping
      Error error = plugin->start();
      REQUIRE_FALSE(error);

      REQUIRE_FALSE(plugin->stop());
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

      boost::shared_ptr<Plugin> plugin(new Plugin(fixture.ioService, cluster, callbacks, factory, 1, 1, 1, 3, 24, 512));

      // start the plugin to begin bootstrapping
      Error error = plugin->start();
      REQUIRE(error);
   }

   test_that("Plugin bootstrap fails if invalid message received")
   {
      IoServiceFixture fixture;

      // create cluster info response and fixture
      std::string clusterInfoType = safe_convert::numberToString(
               ResponseType::ClusterInfoResponse);
      PluginFixture pluginFixture;
      pluginFixture.bootstrapResponse = "{\"invalid\":\"true\", \"messageType\":3,"
                                        "\"requestId\":0,\"responseId\":0}";
      boost::shared_ptr<Cluster> cluster(new Cluster("Non-existent", "Fake Cluster", "/tmp"));
      PluginCallbacks callbacks;

      boost::shared_ptr<Plugin> plugin(new Plugin(fixture.ioService, cluster,
                                                  callbacks, pluginFixture.factory, 5, 5, 5, 3, 24, 512));

      // start the plugin to begin bootstrapping
      Error error = plugin->start();
      REQUIRE(error);
   }

   test_that("Plugin invokes missed heartbeat handler if no heartbeats are received")
   {
      IoServiceFixture fixture;

      // create cluster info response and fixture
      std::string clusterInfoType = safe_convert::numberToString(
               ResponseType::ClusterInfoResponse);
      std::string clusterInfoResponse = "{\"messageType\":" + clusterInfoType +
                                        ",\"requestId\":0, \"responseId\":0}";
      PluginFixture pluginFixture(clusterInfoResponse, false);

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

      boost::shared_ptr<Plugin> plugin(new Plugin(fixture.ioService, cluster, callbacks,
                                                  pluginFixture.factory, 1, 1, 1, 3, 24, 512));

      // start the plugin to begin bootstrapping
      Error error = plugin->start();
      REQUIRE_FALSE(error);

      // don't send any heartbeats by simply waiting
      boost::unique_lock<boost::mutex> lock(mutex);
      bool timedOut = !condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                                        [&](){return callbackInvoked;});

      CHECK(!timedOut);
      CHECK(callbackInvoked);

      REQUIRE_FALSE(plugin->stop());
   }

   test_that("Plugin never invokes missed heartbeat handler if heartbeats are flowing")
   {
      IoServiceFixture fixture;

      // create cluster info response and fixture
      std::string clusterInfoType = safe_convert::numberToString(
               ResponseType::ClusterInfoResponse);
      std::string clusterInfoResponse = "{\"messageType\":" + clusterInfoType +
                                        ",\"requestId\":0, \"responseId\":0}";
      PluginFixture pluginFixture(clusterInfoResponse, true);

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

      boost::shared_ptr<Plugin> plugin(new Plugin(fixture.ioService, cluster,
                                                  callbacks, pluginFixture.factory, 1, 1, 1, 3, 24, 512));

      // start the plugin to begin bootstrapping
      Error error = plugin->start();
      REQUIRE_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      bool timedOut = !condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                                        [&](){return callbackInvoked;});

      CHECK(timedOut);
      CHECK(!callbackInvoked);

      REQUIRE_FALSE(plugin->stop());
   }
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
