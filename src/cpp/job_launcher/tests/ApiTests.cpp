/*
 * ApiTests.cpp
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

#include <boost/algorithm/string.hpp>
#include <boost/filesystem.hpp>

#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/json/JsonRpc.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/SessionSignature.hpp>

#include <launcher/plugins/Plugin.hpp>
#include <launcher/plugins/PluginManager.hpp>
#include <launcher/LauncherApi.hpp>
#include <launcher/LauncherServer.hpp>
#include <launcher/LauncherKey.hpp>

#include <tests/TestThat.hpp>

#include "IoServiceFixture.hpp"
#include "PluginFixture.hpp"
#include "PluginManagerSingleton.hpp"

namespace rstudio {
namespace job_launcher {

using namespace rstudio::core;
using namespace rstudio::job_launcher::plugins;
using namespace rstudio::job_launcher::api::v1;

namespace {

static boost::mutex s_mutex;
static boost::condition_variable s_condition;

boost::shared_ptr<Plugin> pluginFactory(boost::asio::io_service& ioService,
                                        const boost::shared_ptr<Cluster>& cluster,
                                        PluginCallbacks callbacks,
                                        const PluginFixture& pluginFixture)
{
   return boost::shared_ptr<Plugin>(
            new Plugin(ioService, cluster, callbacks, pluginFixture.factory, 1, 1, 3, 24, 512));
}

std::string getSockPath()
{
   static std::string sockPath;
   if (sockPath.empty())
   {
      std::string exePath = boost::filesystem::current_path().string();
      sockPath = exePath + "/launcher.sock";
   }

   return sockPath;
}

boost::shared_ptr<Server> createAndRunServer()
{
   boost::shared_ptr<Server> server(new Server(getSockPath(), true, "rstudio-server"));
   Error error = server->init();

   REQUIRE_FALSE(error);

   error = server->run(2);

   REQUIRE_FALSE(error);

   return server;
}

boost::shared_ptr<http::LocalStreamAsyncClient>
createClient(boost::asio::io_service& ioService,
             const std::string& method,
             const std::string& uri,
             bool includeAuth = true,
             const std::string& username = "test-user")
{
   boost::shared_ptr<http::LocalStreamAsyncClient> client(
            new http::LocalStreamAsyncClient(ioService, FilePath(getSockPath())));
   http::Request& request = client->request();
   request.setMethod(method);
   request.setUri(uri);
   request.setHeader("Accept", "application/json");
   request.setHeader("Connection", "close");

   if (includeAuth)
   {
      http::Cookie authCookie =
            http::secure_cookie::createSecureCookie("user-id", username, request,
                                                     boost::posix_time::time_duration(1, 0, 0, 0),
                                                     "/", false);
      request.setHeader("Cookie", authCookie.cookieHeaderValue());

      Error error = server_core::sessions::signRequest(job_launcher::launcherKey(), request, false);
      if (error)
         LOG_ERROR(error);

   }

   return client;
}

boost::shared_ptr<http::LocalStreamAsyncClient>
createAdminClient(boost::asio::io_service& ioService,
             const std::string& method,
             const std::string& uri)
{
   return createClient(ioService, method, uri, true, "rstudio-server");
}

void handleError(const Error& error, bool* success)
{
   boost::unique_lock<boost::mutex> lock(s_mutex);
   *success = false;
   s_condition.notify_all();
}

void ensureResponseCode(const http::Response& response, int code, bool* success, std::string* body = nullptr)
{
   boost::unique_lock<boost::mutex> lock(s_mutex);
   *success = response.statusCode() == code;
   if (body != nullptr)
      *body = response.body();
   s_condition.notify_all();
}

} //anonymous namespace

test_context("ApiTests")
{
   test_that("Test init")
   {
      // not really a test - just pre-test initialization
      REQUIRE_FALSE(http::secure_cookie::initialize());

      // create rstudio-server and test users needed by these tests
      core::system::ProcessResult result;
      core::system::ProcessOptions options;
      options.threadSafe = true;
      REQUIRE_FALSE(core::system::runCommand("groupadd rstudio-server", options, &result));
      REQUIRE_FALSE(core::system::runCommand("groupadd test-user", options, &result));
      REQUIRE_FALSE(core::system::runCommand("useradd rstudio-server -g rstudio-server", options, &result));
      REQUIRE_FALSE(core::system::runCommand("useradd test-user -g test-user", options, &result));
   }

   test_that("Api can encode/decode job ids")
   {
      std::string jobId = "MyJobId";
      std::string cluster = "MyCluster";

      std::string encodedJobId;
      REQUIRE(encodeJobId(cluster, jobId, &encodedJobId));

      std::string decodedJobId;
      std::string decodedCluster;
      REQUIRE(decodeJobId(encodedJobId, &decodedCluster, &decodedJobId));

      REQUIRE(decodedCluster == cluster);
      REQUIRE(decodedJobId == jobId);
   }

   test_that("Can get status endpoint without authorization")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));
      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/status", false);

      bool success = false;
      client->execute(boost::bind(ensureResponseCode, _1, http::status::Ok, &success, nullptr),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Cannot get info endpoint without authorization")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));
      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/info", false);

      bool success = false;
      client->execute(boost::bind(ensureResponseCode, _1, http::status::Unauthorized, &success, nullptr),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Admin user shows as admin, non admin user does not")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));
      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createAdminClient(server->ioService(), "GET", "/user");

      // check that admin shows as admin
      bool success = false;
      std::string body;
      client->execute(boost::bind(ensureResponseCode, _1, http::status::Ok, &success, &body),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      core::json::Value response;
      REQUIRE(core::json::parse(body, &response));
      REQUIRE(response.type() == core::json::ObjectType);
      core::json::Value isAdmin = response.get_obj()["isAdmin"];
      CHECK((isAdmin.type() == core::json::BooleanType && isAdmin.get_bool()));

      // check that regular user shows as non admin
      success = false;
      body.clear();
      client = createClient(server->ioService(), "GET", "/user");
      client->execute(boost::bind(ensureResponseCode, _1, http::status::Ok, &success, &body),
                      boost::bind(handleError, _1, &success));

      // wait for response
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      REQUIRE(core::json::parse(body, &response));
      REQUIRE(response.type() == core::json::ObjectType);
      core::json::Value isUserAdmin = response.get_obj()["isAdmin"];
      CHECK((isUserAdmin.type() == core::json::BooleanType && !isUserAdmin.get_bool()));

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Api returns Bad Request error for request for invalid job id")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));
      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/jobs/InvalidJobId");

      bool success = false;
      client->execute(boost::bind(ensureResponseCode, _1, http::status::BadRequest, &success, nullptr),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Api returns Not Found error for request with job id for non-existent cluster")
   {
      PluginFixture pluginFixture;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));
      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      std::string jobId;
      CHECK (encodeJobId("Fake Cluster 2", "MyJobId", &jobId));

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/jobs/" + jobId);

      bool success = false;
      client->execute(boost::bind(ensureResponseCode, _1, http::status::NotFound, &success, nullptr),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Api returns successful response for get job call")
   {
      PluginFixture pluginFixture;

      // create job state response that will be sent from fixture
      json::Object responseJson;
      json::Array jobsArray;
      json::Object jobObj;
      jobObj["id"] = "MyJobId";
      jobObj["name"] = "A happy little job";
      jobObj["status"] = "Running";
      jobObj["exitCode"] = -1;
      jobsArray.push_back(jobObj);
      responseJson["requestId"] = 1;
      responseJson["responseId"] = 1;
      responseJson["messageType"] = ResponseType::JobStateResponse;
      responseJson["jobs"] = jobsArray;
      pluginFixture.jobStateResponse = json::write(responseJson);

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));
      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      std::string jobId;
      CHECK (encodeJobId("Fake Cluster", "MyJobId", &jobId));

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/jobs/" + jobId);

      bool success = false;
      std::string body;
      client->execute(boost::bind(ensureResponseCode, _1, http::status::Ok, &success, &body),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      // verify that we received the single job object and that it is correct
      json::Value jobResponse;
      CHECK(json::parse(body, &jobResponse));
      CHECK(jobResponse.type() == json::ObjectType);

      const json::Object& obj = jobResponse.get_obj();

      std::string id;
      std::string name;
      std::string status;
      int exitCode;

      CHECK_FALSE(json::readObject(obj, "id", &id, "name", &name, "status", &status, "exitCode", &exitCode));

      // check that returned ID was the encoded job ID
      CHECK(id == jobId);

      // check that other returned params are the same
      CHECK(name == jobObj["name"].get_value<std::string>());
      CHECK(status == jobObj["status"].get_value<std::string>());
      CHECK(exitCode == jobObj["exitCode"].get_value<int>());

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Api returns forbidden error for get job call for cluster user has no access to")
   {
      PluginFixture pluginFixture;

      // create job state response that will be sent from fixture
      json::Object responseJson;
      json::Array jobsArray;
      json::Object jobObj;
      jobObj["id"] = "MyJobId";
      jobObj["name"] = "A happy little job";
      jobObj["status"] = "Running";
      jobObj["exitCode"] = -1;
      jobsArray.push_back(jobObj);
      responseJson["requestId"] = 1;
      responseJson["responseId"] = 1;
      responseJson["messageType"] = ResponseType::JobStateResponse;
      responseJson["jobs"] = jobsArray;
      pluginFixture.jobStateResponse = json::write(responseJson);

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(
                            new Cluster("Non-existent", "Fake Cluster", "/tmp",
                                        std::set<std::string>{"fakegroup-doesnotexist"})));

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));
      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      std::string jobId;
      CHECK (encodeJobId("Fake Cluster", "MyJobId", &jobId));

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/jobs/" + jobId);

      bool success = false;
      std::string body;
      client->execute(boost::bind(ensureResponseCode, _1, http::status::Forbidden, &success, &body),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status - FORBIDDEN
      CHECK(success);

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Api returns successful response for get jobs call")
   {
      PluginFixture fixture1;
      PluginFixture fixture2;
      int instanceCount = 0;

      // create job state responses that will be sent from the fixtures
      json::Object responseJson;
      json::Array jobsArray;
      json::Object jobObj;
      jobObj["id"] = "MyJobId";
      jobObj["name"] = "A happy little job";
      jobObj["status"] = "Running";
      jobObj["exitCode"] = -1;
      jobsArray.push_back(jobObj);
      responseJson["requestId"] = 1;
      responseJson["responseId"] = 1;
      responseJson["messageType"] = ResponseType::JobStateResponse;
      responseJson["jobs"] = jobsArray;
      std::string responseStr = json::write(responseJson);
      fixture1.jobStateResponse = responseStr;
      fixture2.jobStateResponse = responseStr;

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster 2", "/tmp")));

      auto factory = [&](boost::asio::io_service& ioService,
                         const boost::shared_ptr<Cluster>& cluster,
                         PluginCallbacks callbacks)
      {
         return boost::shared_ptr<Plugin>(
                  new Plugin(ioService, cluster, callbacks,
                             instanceCount++ > 0 ? fixture1.factory : fixture2.factory, 1, 1, 3, 24, 512));
      };

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(), factory));

      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      std::string jobId1;
      CHECK (encodeJobId("Fake Cluster", "MyJobId", &jobId1));

      std::string jobId2;
      CHECK (encodeJobId("Fake Cluster 2", "MyJobId", &jobId2));

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/jobs");

      bool success = false;
      std::string body;
      client->execute(boost::bind(ensureResponseCode, _1, http::status::Ok, &success, &body),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      // verify that we received two of the same job object and that they are correct
      json::Value jobResponse;
      CHECK(json::parse(body, &jobResponse));
      CHECK(jobResponse.type() == json::ArrayType);

      const json::Array& responseArray = jobResponse.get_array();
      CHECK(responseArray.size() == 2);

      std::vector<std::string> jobIds;
      for (json::Value jobJson : responseArray)
      {
         CHECK(jobJson.type() == json::ObjectType);

         const json::Object& obj = jobJson.get_obj();

         std::string id;
         std::string name;
         std::string status;
         int exitCode;

         CHECK_FALSE(json::readObject(obj, "id", &id, "name", &name, "status", &status, "exitCode", &exitCode));
         jobIds.push_back(id);

         // check that returned ID was one the encoded job IDs
         CHECK((id == jobId1 || id == jobId2));

         // check that other returned params are the same
         CHECK(name == jobObj["name"].get_value<std::string>());
         CHECK(status == jobObj["status"].get_value<std::string>());
         CHECK(exitCode == jobObj["exitCode"].get_value<int>());
      }

      // check to make sure the two job ids returned are different
      // (since they come from different clusters)
      CHECK(jobIds.at(0) != jobIds.at(1));

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Api returns successful responses for get job statuses call")
   {
      PluginFixture fixture1;
      PluginFixture fixture2;
      std::atomic<int> instanceCount(0);

      // create job status responses that will be sent from the fixtures
      json::Object responseJson;
      json::Array sequencesArray;
      json::Object sequence;
      sequence["requestId"] = 1;
      sequence["seqId"] = 2;
      sequencesArray.push_back(sequence);
      responseJson["responseId"] = 2;
      responseJson["TEST_responseId"] = 2;
      responseJson["messageType"] = ResponseType::JobStatusResponse;
      responseJson["sequences"] = sequencesArray;
      responseJson["id"] = "MyJobId";
      responseJson["name"] = "Happy little job";
      responseJson["status"] = "Running";
      std::string responseStr = json::write(responseJson);
      fixture1.jobStatusResponses.push_back(responseStr);
      sequence["seqId"] = 1;
      sequencesArray.at(0) = sequence;
      responseJson["sequences"] = sequencesArray;
      responseJson["responseId"] = 1;
      responseJson["TEST_responseId"] = 1;
      responseJson["status"] = "Pending";
      responseStr = json::write(responseJson);
      fixture1.jobStatusResponses.push_back(responseStr);
      sequence["seqId"] = 3;
      sequencesArray.at(0) = sequence;
      responseJson["sequences"] = sequencesArray;
      responseJson["responseId"] = 3;
      responseJson["TEST_responseId"] = 3;
      responseJson["status"] = "Complete";
      responseStr = json::write(responseJson);
      fixture1.jobStatusResponses.push_back(responseStr);
      sequence["seqId"] = 1;
      sequencesArray.at(0) = sequence;
      responseJson["sequences"] = sequencesArray;
      responseJson["id"] = "MyJobId2";
      responseJson["name"] = "My moonlight job";
      responseJson["status"] = "Running";
      responseJson["responseId"] = 1;
      responseJson["TEST_responseId"] = 1;
      responseStr = json::write(responseJson);
      fixture2.jobStatusResponses.push_back(responseStr);
      responseJson["status"] = "Failed";
      sequence["seqId"] = 2;
      sequencesArray.at(0) = sequence;
      responseJson["sequences"] = sequencesArray;
      responseJson["responseId"] = 2;
      responseJson["TEST_responseId"] = 2;
      responseStr = json::write(responseJson);
      fixture2.jobStatusResponses.push_back(responseStr);

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster 2", "/tmp")));

      auto factory = [&](boost::asio::io_service& ioService,
                         const boost::shared_ptr<Cluster>& cluster,
                         PluginCallbacks callbacks)
      {
         boost::shared_ptr<Plugin> plugin(new Plugin(ioService, cluster, callbacks,
                                   instanceCount == 0 ? fixture1.factory : fixture2.factory, 1, 1, 3, 24, 512));
         instanceCount.fetch_add(1);
         return plugin;
      };

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(), factory));

      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      std::string jobId1;
      CHECK (encodeJobId("Fake Cluster", "MyJobId", &jobId1));

      std::string jobId2;
      CHECK (encodeJobId("Fake Cluster 2", "MyJobId2", &jobId2));

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/jobs/status");

      bool success = false;
      std::vector<std::string> chunks;

      auto chunkHandler = [&](const http::Response& response, const std::string& chunk)
      {
         boost::unique_lock<boost::mutex> lock(s_mutex);

         success = response.statusCode() == http::status::Ok;

         chunks.push_back(chunk);

         if (chunks.size() == 5)
            s_condition.notify_all();

         return true;
      };

      client->execute(boost::bind(ensureResponseCode, _1, http::status::Ok, &success, nullptr),
                      boost::bind(handleError, _1, &success),
                      chunkHandler);

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      if (chunks.size() != 5)
         CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                                  [&](){return chunks.size() == 5;}));
      lock.unlock();

      // verify that we received the correct status
      CHECK(success);
      CHECK(chunks.size() == 5);

      // verify that the chunks are ordered properly
      int expectedSeq1 = 1;
      int expectedSeq2 = 1;
      BOOST_FOREACH(const std::string& chunk, chunks)
      {
         json::Value val;
         CHECK(json::parse(chunk, &val));
         CHECK(val.type() == json::ObjectType);

         json::Object obj = val.get_obj();

         std::string id = obj["id"].get_value<std::string>();
         CHECK((id == jobId1 || id == jobId2));

         int responseId = obj["TEST_responseId"].get_value<int>();

         if (id == jobId1)
            CHECK(responseId == expectedSeq1++);
         else
            CHECK(responseId == expectedSeq2++);
      }

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

   test_that("Api returns successful responses for get job output call")
   {
      PluginFixture pluginFixture;

      // create output responses that will be sent from the fixture
      std::string output1 = "This is the first part of output. ";
      std::string output2 = "This is the second. Isn't that neat?";
      json::Object responseJson;
      responseJson["requestId"] = 1;
      responseJson["responseId"] = 2;
      responseJson["messageType"] = ResponseType::JobOutputResponse;
      responseJson["output"] = output2;
      responseJson["outputType"] = "mixed";
      responseJson["seqId"] = 2;
      responseJson["complete"] = true;
      std::string responseStr = json::write(responseJson);
      pluginFixture.jobOutputResponses.push_back(responseStr);
      responseJson["responseId"] = 1;
      responseJson["seqId"] = 1;
      responseJson["output"] = output1;
      responseJson["outputType"] = "mixed";
      responseJson["complete"] = false;
      responseStr = json::write(responseJson);
      pluginFixture.jobOutputResponses.push_back(responseStr);

      std::vector<boost::shared_ptr<Cluster> > clusters;
      clusters.push_back(boost::shared_ptr<Cluster>(new Cluster("Non-existent", "Fake Cluster", "/tmp")));

      // initialize plugin manager (so api layer can use PluginManager singleton)
      pluginManagerRef().reset(
               new PluginManager(2, clusters, 120, boost::function<void()>(),
                                 boost::bind(&pluginFactory, _1, _2, _3, boost::cref(pluginFixture))));

      pluginManagerRef()->start();

      boost::shared_ptr<Server> server = createAndRunServer();

      std::string jobId;
      CHECK (encodeJobId("Fake Cluster", "MyJobId", &jobId));

      boost::shared_ptr<http::LocalStreamAsyncClient> client =
            createClient(server->ioService(), "GET", "/jobs/" + jobId + "/output");

      bool success = false;
      std::vector<std::string> chunks;

      auto chunkHandler = [&](const http::Response& response, const std::string& chunk)
      {
         boost::unique_lock<boost::mutex> lock(s_mutex);

         success = response.statusCode() == http::status::Ok;

         if (!chunk.empty())
            chunks.push_back(chunk);
         else
            s_condition.notify_all();

         return true;
      };

      client->execute(boost::bind(ensureResponseCode, _1, http::status::Ok, &success, nullptr),
                      boost::bind(handleError, _1, &success),
                      chunkHandler);

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      if (chunks.size() != 2)
         CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                                  [&](){return chunks.size() == 2;}));
      lock.unlock();

      // verify that we received the correct status
      CHECK(success);
      CHECK(chunks.size() == 2);

      // verify that the chunks are ordered properly
      json::Value chunk1;
      CHECK(json::parse(chunks.at(0), &chunk1));
      CHECK(chunk1.type() == json::ObjectType);
      json::Object obj1 = chunk1.get_obj();
      std::string receivedOutput1 = obj1["output"].get_str();

      json::Value chunk2;
      CHECK(json::parse(chunks.at(1), &chunk2));

      CHECK(chunk2.type() == json::ObjectType);
      json::Object obj2 = chunk2.get_obj();
      std::string receivedOutput2 = obj2["output"].get_str();

      CHECK(receivedOutput1 == output1);
      CHECK(receivedOutput2 == output2);

      server->stop();
      server->waitUntilStopped();
      plugins::pluginManagerRef()->stop();
   }

} // test_context

} // namespace job_launcher
} // namespace rstudio
