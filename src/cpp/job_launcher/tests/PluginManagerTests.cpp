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
#include <shared_core/SafeConvert.hpp>
#include <core/system/Crypto.hpp>
#include <core/Thread.hpp>

#include <launcher/plugins/PluginManager.hpp>
#include <tests/TestThat.hpp>

#include "MemoryAsioChildProcess.hpp"
#include "PluginFixture.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace plugins {

boost::shared_ptr<Plugin> pluginFactory(boost::asio::io_service& ioService,
                                        const boost::shared_ptr<Cluster>& cluster,
                                        PluginCallbacks callbacks,
                                        const PluginFixture& pluginFixture)
{
   return boost::shared_ptr<Plugin>(
            new Plugin(ioService, cluster, callbacks, pluginFixture.factory, 1, 1, 3, 24, 512));
}

test_context("PluginManagerTests")
{
   test_that("PluginManager fails to start when a plugin fails to start")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster 2", "/tmp/23532afjasf/non-existent")));


      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK(error);

      manager->stop();
   }

   test_that("PluginManager starts successfully when all plugins start")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      manager->stop();
   }

   test_that("PluginManager invokes total failure when plugin exits and fails to restart")
   {
      PluginFixture pluginFixture;
      pluginFixture.heartbeat = false;
      pluginFixture.successfulRestart = false;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::mutex mutex;
      boost::condition_variable cv;
      bool failureInvoked = false;

      boost::function<void(void)> onTotalFailure = [&] {
         LOCK_MUTEX(mutex);
         {
            failureInvoked = true;
            cv.notify_all();
         }
         END_LOCK_MUTEX
      };

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, onTotalFailure,
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(10),
                                                                 [&](){return failureInvoked;});

      CHECK(!timedOut);
      CHECK(failureInvoked);
      manager->stop();
   }

   test_that("PluginManager invokes error handler when invalid response type is received for a request")
   {
      PluginFixture pluginFixture;
      int responseType = ResponseType::JobStatusResponse;
      std::string responseTypeStr = safe_convert::numberToString(responseType);
      pluginFixture.jobStateResponse = "{\"messageType\":" + responseTypeStr +
            ",\"sequences\":[{\"requestId\":1,\"seqId\":1}], \"responseId\":1, \"id\":\"JOB-ID-1\", \"name\":\"my job!\","
            "\"status\":\"success\", \"exitCode\": -1}";

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::mutex mutex;
      boost::condition_variable cv;
      bool errorInvoked = false;

      boost::function<void(const boost::shared_ptr<ErrorResponse>& error)> onError =
      [&](const boost::shared_ptr<ErrorResponse>& error) {
         LOCK_MUTEX(mutex);
         {
            errorInvoked = true;
            cv.notify_all();
         }
         END_LOCK_MUTEX
      };

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      error = manager->sendRequest("Fake Cluster",
                                   JobStateRequest(1, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                  JobStateResponseHandler(),
                                   onError);
      CHECK_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      if (!errorInvoked)
      {
         bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(10),
                                                                    [&](){return errorInvoked;});
         CHECK(!timedOut);
      }
      lock.unlock();

      CHECK(errorInvoked);
      manager->stop();
   }

   test_that("PluginManager returns error when request comes in for non-existent plugin")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));


      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      error = manager->sendRequest("Fake Cluster 2",
                                   JobStateRequest(1, "bode", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                  JobStateResponseHandler(),
                                   ErrorResponseHandler());
      CHECK(error);
      manager->stop();
   }

   test_that("PluginManager invokes error when request comes in for plugin that is restarting")
   {
      PluginFixture pluginFixture;
      pluginFixture.heartbeat = false;
      pluginFixture.successfulRestart = false;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      auto testPluginFactory = [&](boost::asio::io_service& ioService,
                              const boost::shared_ptr<Cluster>& cluster,
                              PluginCallbacks callbacks)
      {
         // return a plugin with a long bootstrap timeout
         return boost::shared_ptr<Plugin>(
                  new Plugin(ioService, cluster, callbacks, pluginFixture.factory, 5, 1, 3, 24, 512));
      };

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 testPluginFactory));

      Error error = manager->start();
      CHECK_FALSE(error);

      error = manager->sendRequest("Fake Cluster",
                                   JobStateRequest(1, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                  JobStateResponseHandler(),
                                   ErrorResponseHandler());
      CHECK_FALSE(error);

      // wait enough time for the plugin to be restarted (from not heartbeating)
      boost::this_thread::sleep(boost::posix_time::seconds(5));

      // send a new request - this should fail since the plugin is restarting
      error = manager->sendRequest("Fake Cluster",
                                   JobStateRequest(2, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                  JobStateResponseHandler(),
                                   ErrorResponseHandler());
      CHECK(error);
      manager->stop();
   }

   test_that("PluginManager generates error for all outstanding requests for plugin that is restarting")
   {
      PluginFixture pluginFixture;
      pluginFixture.heartbeat = false;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      boost::mutex mutex;
      boost::condition_variable cv;
      int invocations = 0;

      boost::function<void(const boost::shared_ptr<ErrorResponse>& error)> onError =
      [&](const boost::shared_ptr<ErrorResponse>& error) {
         LOCK_MUTEX(mutex);
         {
            invocations++;
            if (invocations == 10)
               cv.notify_all();
         }
         END_LOCK_MUTEX
      };

      std::vector<StreamCancellationHandle> handles;
      for (int i = 0; i < 10; ++i)
      {
         StreamCancellationHandle handle;
         error = manager->sendRequest("Fake Cluster",
                                      JobStatusRequest(i, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                      &handle,
                                      JobStatusResponseHandler(),
                                      onError);
         handles.push_back(handle);
         CHECK_FALSE(error);
      }

      boost::unique_lock<boost::mutex> lock(mutex);
      bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(10),
                                                                 [&](){return invocations == 10;});
      lock.unlock();

      CHECK_FALSE(timedOut);
      CHECK(invocations == 10);
      manager->stop();
   }

   test_that("PluginManager invokes correct request callback for streaming responses")
   {
      PluginFixture pluginFixture;
      std::string responseTypeStr = safe_convert::numberToString(ResponseType::JobStatusResponse);
      pluginFixture.jobStatusResponse = "{\"messageType\":" + responseTypeStr +
                  ",\"sequences\":[{\"requestId\":1,\"seqId\":1}], \"responseId\":1, \"id\":\"JOB-ID-1\", \"name\":\"my job!\","
                  "\"status\":\"success\", \"exitCode\": -1}";

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      boost::mutex mutex;
      boost::condition_variable cv;
      bool invoked = false;
      bool errorOccurred = false;

      boost::function<void(const boost::shared_ptr<ErrorResponse>& error)> onError =
      [&](const boost::shared_ptr<ErrorResponse>& error) {
         LOCK_MUTEX(mutex);
         {
            errorOccurred = true;
         }
         END_LOCK_MUTEX
      };

      boost::function<void(const boost::shared_ptr<JobStatusResponse>& update)> onResponse =
      [&](const boost::shared_ptr<JobStatusResponse>& update) {
         LOCK_MUTEX(mutex);
         {
            CHECK(update->jobName == "my job!");
            CHECK(update->jobId == "JOB-ID-1");
            CHECK(update->sequences.at(0).requestId == 1);
            invoked = true;
            cv.notify_all();
         }
         END_LOCK_MUTEX
      };

      std::vector<StreamCancellationHandle> handles;
      StreamCancellationHandle handle;
      error = manager->sendRequest("Fake Cluster",
                                   JobStatusRequest(1, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                   &handle, onResponse, onError);
      handles.push_back(handle);
      CHECK_FALSE(error);

      for (int i = 2; i < 10; ++i)
      {
         StreamCancellationHandle h;
         error = manager->sendRequest("Fake Cluster",
                                      JobStatusRequest(i, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-100"),
                                      &h, JobStatusResponseHandler(), onError);
         handles.push_back(h);
         CHECK_FALSE(error);
      }

      boost::unique_lock<boost::mutex> lock(mutex);
      if (!invoked)
      {
         bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(10),
                                                                    [&](){return invoked;});
         CHECK_FALSE(timedOut);
      }

      lock.unlock();

      CHECK_FALSE(errorOccurred);
      CHECK(invoked);
      manager->stop();
   }

   test_that("PluginManager invokes error handler on request timeout")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 2, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      boost::mutex mutex;
      boost::condition_variable cv;
      bool errorOccurred = false;

      boost::function<void(const boost::shared_ptr<ErrorResponse>& error)> onError =
      [&](const boost::shared_ptr<ErrorResponse>& error) {
         LOCK_MUTEX(mutex);
         {
            errorOccurred = true;
            CHECK(error->errorCode == ResponseError::Timeout);
            cv.notify_all();
         }
         END_LOCK_MUTEX
      };

      error = manager->sendRequest("Fake Cluster",
                                   JobStateRequest(1, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                   JobStateResponseHandler(), onError);
      CHECK_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      if (!errorOccurred)
      {
         bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                                    [&](){return errorOccurred;});
         CHECK_FALSE(timedOut);
      }

      CHECK(errorOccurred);
      manager->stop();
   }

   test_that("PluginManager does not invoke error handler for request timeout for streaming request")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 2, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      boost::mutex mutex;
      boost::condition_variable cv;
      bool errorOccurred = false;

      boost::function<void(const boost::shared_ptr<ErrorResponse>& error)> onError =
      [&](const boost::shared_ptr<ErrorResponse>& error) {
         LOCK_MUTEX(mutex);
         {
            errorOccurred = true;
            cv.notify_all();
         }
         END_LOCK_MUTEX
      };

      StreamCancellationHandle handle;
      error = manager->sendRequest("Fake Cluster",
                                   JobStatusRequest(1, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                   &handle, JobStatusResponseHandler(), onError);
      CHECK_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      if (!errorOccurred)
      {
         bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                                    [&](){return errorOccurred;});
         CHECK(timedOut);
      }

      CHECK_FALSE(errorOccurred);
      manager->stop();
   }

   test_that("PluginManager correctly buffers and reorders stream messages")
   {
      PluginFixture pluginFixture;
      std::string responseTypeStr = safe_convert::numberToString(ResponseType::JobStatusResponse);

      std::vector<std::string> jobStatuses =
      {
         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":2}], \"responseId\":2, \"id\":\"JOB-ID-1\", \"name\":\"my job!\","
         "\"status\":\"pending\", \"exitCode\": -1}",

         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":3}], \"responseId\":3, \"id\":\"JOB-ID-1\", \"name\":\"my job!\","
         "\"status\":\"complete\", \"exitCode\": 0}",

         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":1}], \"responseId\":1, \"id\":\"JOB-ID-1\", \"name\":\"my job!\","
         "\"status\":\"running\", \"exitCode\": -1}"
      };

      pluginFixture.jobStatusResponses = jobStatuses;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      boost::mutex mutex;
      boost::condition_variable cv;
      std::vector<json::Object> responses;
      bool errorOccurred = false;

      boost::function<void(const boost::shared_ptr<ErrorResponse>& error)> onError =
      [&](const boost::shared_ptr<ErrorResponse>& error) {
         LOCK_MUTEX(mutex);
         {
            errorOccurred = true;
         }
         END_LOCK_MUTEX
      };

      boost::function<void(const boost::shared_ptr<JobStatusResponse>& update)> onResponse =
      [&](const boost::shared_ptr<JobStatusResponse>& update) {
         LOCK_MUTEX(mutex)
         {
            CHECK(update->jobName == "my job!");
            CHECK(update->jobId == "JOB-ID-1");
            CHECK(update->sequences.at(0).requestId == 1);
            responses.push_back(update->data);

            if (responses.size() == 3)
               cv.notify_all();
         }
         END_LOCK_MUTEX
      };

      StreamCancellationHandle handle;
      error = manager->sendRequest("Fake Cluster",
                                   JobStatusRequest(1, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                   &handle, onResponse, onError);
      CHECK_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      if (responses.size() != 3)
      {
         bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(10),
                                                                    [&](){return responses.size() == 3;});
         CHECK_FALSE(timedOut);
      }

      lock.unlock();

      CHECK_FALSE(errorOccurred);
      CHECK(responses.size() == 3);

      json::Array sequences;
      CHECK_FALSE(json::readObject(responses.at(0), "sequences", &sequences));
      CHECK(sequences.getSize() == 1);

      int seqId;
      CHECK_FALSE(json::readObject(sequences.getValueAt(0).getObject(), "seqId", &seqId));
      CHECK(seqId == 1);

      CHECK_FALSE(json::readObject(responses.at(1), "sequences", &sequences));
      CHECK(sequences.getSize() == 1);

      CHECK_FALSE(json::readObject(sequences.getValueAt(0).getObject(), "seqId", &seqId));
      CHECK(seqId == 2);

      CHECK_FALSE(json::readObject(responses.at(2), "sequences", &sequences));
      CHECK(sequences.getSize() == 1);

      CHECK_FALSE(json::readObject(sequences.getValueAt(0).getObject(), "seqId", &seqId));
      CHECK(seqId == 3);

      manager->stop();
   }

   test_that("PluginManager correctly calls onComplete for completed stream")
   {
      PluginFixture pluginFixture;
      std::string responseTypeStr = safe_convert::numberToString(
               ResponseType::JobResourceUtilizationResponse);

      std::vector<std::string> jobResourceUtils =
      {
         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":2}], \"responseId\":2, \"name\":\"my job!\","
         "\"cpuUsage\": 50, \"complete\": false}",

         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":3}], \"responseId\":3, \"name\":\"my job!\","
         "\"cpuUsage\": 5, \"complete\": true}",

         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":1}], \"responseId\":1, \"name\":\"my job!\","
         "\"cpuUsage\": 100, \"complete\": false}"
      };

      pluginFixture.jobResourceUtilResponses = jobResourceUtils;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      boost::mutex mutex;
      boost::condition_variable cv;
      std::vector<json::Object> responses;
      bool errorOccurred = false;
      bool complete = false;

      boost::function<void(const boost::shared_ptr<ErrorResponse>& error)> onError =
      [&](const boost::shared_ptr<ErrorResponse>& error) {
         LOCK_MUTEX(mutex);
         {
            errorOccurred = true;
         }
         END_LOCK_MUTEX
      };

      int nextSeqId = 1;
      boost::function<void(const boost::shared_ptr<JobResourceUtilizationResponse>& update)> onResponse =
      [&](const boost::shared_ptr<JobResourceUtilizationResponse>& update) {
         LOCK_MUTEX(mutex)
         {
            CHECK(update->sequences.at(0).seqId == nextSeqId++);
            responses.push_back(update->data);
         }
         END_LOCK_MUTEX
      };

      boost::function<void(void)> onComplete =
      [&]() {
         LOCK_MUTEX(mutex)
         {
            complete = true;
            cv.notify_all();
         }
         END_LOCK_MUTEX
      };

      StreamCancellationHandle handle;
      error = manager->sendRequest("Fake Cluster",
                                   JobResourceUtilizationRequest(1, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                   &handle, onResponse, onError, onComplete);
      CHECK_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      if (responses.size() != 3)
      {
         bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(10),
                                                                    [&](){return responses.size() == 3;});
         CHECK_FALSE(timedOut);
      }

      lock.unlock();

      CHECK_FALSE(errorOccurred);
      CHECK(complete);
      CHECK(responses.size() == 3);

      manager->stop();
   }

   test_that("PluginManager correctly sends cancel request when cancellation handle is destroyed")
   {
      PluginFixture pluginFixture;
      std::string responseTypeStr = safe_convert::numberToString(ResponseType::JobStatusResponse);

      std::vector<std::string> jobStatuses =
      {
         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":2}], \"responseId\":2, \"id\":\"JOB-ID-1\", \"name\":\"my job!\","
         "\"status\":\"pending\", \"exitCode\": -1}",

         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":3}], \"responseId\":3, \"id\":\"JOB-ID-1\", \"name\":\"my job!\","
         "\"status\":\"complete\", \"exitCode\": 0}",

         "{\"messageType\":" + responseTypeStr +
         ",\"sequences\":[{\"requestId\":1,\"seqId\":1}], \"responseId\":1, \"id\":\"JOB-ID-1\", \"name\":\"my job!\","
         "\"status\":\"running\", \"exitCode\": -1}"
      };

      pluginFixture.jobStatusResponses = jobStatuses;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      boost::shared_ptr<PluginManager> manager(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      Error error = manager->start();
      CHECK_FALSE(error);

      boost::mutex mutex;
      boost::condition_variable cv;
      std::vector<json::Object> responses;
      bool errorOccurred = false;
      StreamCancellationHandle handle;

      boost::function<void(const boost::shared_ptr<ErrorResponse>& error)> onError =
      [&](const boost::shared_ptr<ErrorResponse>& error) {
         LOCK_MUTEX(mutex);
         {
            errorOccurred = true;
         }
         END_LOCK_MUTEX
      };

      boost::function<void(const boost::shared_ptr<JobStatusResponse>& update)> onResponse =
      [&](const boost::shared_ptr<JobStatusResponse>& update) {
         LOCK_MUTEX(mutex)
         {
            CHECK(update->jobName == "my job!");
            CHECK(update->jobId == "JOB-ID-1");
            CHECK(update->sequences.at(0).requestId == 1);
            responses.push_back(update->data);

            if (responses.size() == 3)
            {
               handle.reset();
               cv.notify_all();
            }
         }
         END_LOCK_MUTEX
      };

      error = manager->sendRequest("Fake Cluster",
                                   JobStatusRequest(1, "bdoe", "bdoe", "ENCODED-JOB-ID-1", "JOB-ID-1"),
                                   &handle, onResponse, onError);
      CHECK_FALSE(error);

      boost::unique_lock<boost::mutex> lock(mutex);
      if (responses.size() != 3)
      {
         bool timedOut = !cv.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(10),
                                                                    [&](){return responses.size() == 3;});
         CHECK_FALSE(timedOut);
      }

      lock.unlock();

      CHECK_FALSE(errorOccurred);
      CHECK(responses.size() == 3);
      CHECK(pluginFixture.receivedCancellation);

      manager->stop();
   }
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
