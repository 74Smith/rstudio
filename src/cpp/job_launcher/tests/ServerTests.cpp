/*
 * ServerTests.cpp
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

#include <boost/bind.hpp>
#include <boost/filesystem.hpp>
#include <boost/thread.hpp>
#include <boost/thread/condition_variable.hpp>

#include <shared_core/FilePath.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/AuthCookies.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/system/PosixSystem.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/SessionSignature.hpp>

#include <launcher/Cluster.hpp>
#include <launcher/plugins/PluginManager.hpp>
#include <launcher/LauncherKey.hpp>
#include <launcher/LauncherServer.hpp>
#include <tests/TestThat.hpp>

#include "PluginManagerSingleton.hpp"

using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {

static boost::mutex s_mutex;
static boost::condition_variable s_condition;

namespace {

void handleResponse(const core::http::Response& response, bool* success)
{
   boost::unique_lock<boost::mutex> lock(s_mutex);
   *success = true;
   s_condition.notify_all();
}

void handleError(const core::Error& error, bool* success)
{
   boost::unique_lock<boost::mutex> lock(s_mutex);
   *success = false;
   s_condition.notify_all();
}

void ensureResponseCode(const core::http::Response& response, int code, bool* success)
{
   boost::unique_lock<boost::mutex> lock(s_mutex);
   *success = response.statusCode() == code;
   s_condition.notify_all();
}

/* TEST USING THIS CURRENTLY COMMENTED OUT
bool hasIpv6()
{
   std::vector<IpAddress> addresses;
   ipAddresses(&addresses, true);

   for (const IpAddress& addr : addresses)
   {
      if (addr.addr == "::1")
         return true;
   }

   return false;
}
*/
} // anonymous namespace

test_context("ServerTests")
{
   // several tests assume executing user has write permissions to current directory!

   test_that("Local unix domain socket server will not initialize with invalid path")
   {
      Server server("123456");
      core::Error error = server.init();
      REQUIRE(error);
   }

   test_that("Local unix domain socket server will initialize with valid path")
   {
      std::string exePath = boost::filesystem::current_path().string();
      Server server(exePath + "/launcher.sock");
      core::Error error = server.init();
      REQUIRE_FALSE(error);
   }

   test_that("Local TCP socket server will not initialize with invalid address")
   {
      std::string addr = "923.42.55.6";
      std::string port = "5050";
      Server server(addr, port);
      core::Error error = server.init();
      REQUIRE(error);
   }

   test_that("Local TCP socket server will not initialize with invalid port")
   {
      std::string addr = "127.0.0.1";
      std::string port = "this is not a real port";
      Server server(addr, port);
      core::Error error = server.init();
      REQUIRE(error);
   }

   test_that("Local TCP socket server will initialize with valid address and port")
   {
      std::string addr = "127.0.0.1";
      std::string port = "62435";
      Server server(addr, port);
      core::Error error = server.init();
      REQUIRE_FALSE(error);
   }

   test_that("Local unix domain socket server will run and receive requests")
   {
      std::string exePath = boost::filesystem::current_path().string();
      std::string sockPath = exePath + "/launcher.sock";
      Server server(sockPath);

      core::Error error = server.init();
      REQUIRE_FALSE(error);
      error = server.run(2); // use two threads

      boost::shared_ptr<core::http::LocalStreamAsyncClient> client(
               new core::http::LocalStreamAsyncClient(server.ioService(), core::FilePath(sockPath)));
      core::http::Request& request = client->request();
      request.setMethod("GET");
      request.setUri("/jobs");
      request.setHeader("Accept", "application/json");
      request.setHeader("Connection", "close");

      // sign request
      error = server_core::sessions::signRequest(job_launcher::launcherKey(), request, false);
      REQUIRE_FALSE(error);

      // send request
      bool success = false;
      client->execute(boost::bind(handleResponse, _1, &success), boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received a response and not an error
      CHECK(success);

      server.stop();
      server.waitUntilStopped();
   }

   test_that("TCP socket server will run and receive requests")
   {
      std::string address = "127.0.0.1";
      std::string port = "58763";
      Server server(address, port);

      core::Error error = server.init();
      REQUIRE_FALSE(error);
      error = server.run(2); // use two threads

      boost::shared_ptr<core::http::TcpIpAsyncClient> client(
               new core::http::TcpIpAsyncClient(server.ioService(), address, port));
      core::http::Request& request = client->request();
      request.setMethod("GET");
      request.setUri("/jobs");
      request.setHeader("Accept", "application/json");
      request.setHeader("Connection", "close");

      // sign request
      error = server_core::sessions::signRequest(job_launcher::launcherKey(), request, false);
      REQUIRE_FALSE(error);

      // send request
      bool success = false;
      client->execute(boost::bind(handleResponse, _1, &success), boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received a response and not an error
      CHECK(success);

      server.stop();
      server.waitUntilStopped();
   }

   /* TEST CURRENTLY COMMENTED OUT
    * These tests run on Docker containers that do not support IPv6, even though checking for
    * IPv6 indicates that it should be available. Until IPv6 can be enabled on the build hosts,
    * these tests will remain commented out
   test_that("TCP socket server will run and receive requests for IPv6")
   {
      if (!hasIpv6())
      {
         std::cout << "No IPv6 detected - skipping test" << std::endl;
         return;
      }

      std::string address = "::1";
      std::string port = "58763";
      Server server(address, port);

      core::Error error = server.init();
      REQUIRE_FALSE(error);
      error = server.run(2); // use two threads

      boost::shared_ptr<core::http::TcpIpAsyncClient> client(
               new core::http::TcpIpAsyncClient(server.ioService(), address, port));
      core::http::Request& request = client->request();
      request.setMethod("GET");
      request.setUri("/jobs");
      request.setHeader("Accept", "application/json");
      request.setHeader("Connection", "close");

      // send request
      bool success = false;
      client->execute(boost::bind(handleResponse, _1, &success), boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5)));

      // verify that we received a response and not an error
      CHECK(success);

      server.stop();
      server.waitUntilStopped();
   }
   */

   test_that("Server will send 404 for errant URI")
   {
      std::string exePath = boost::filesystem::current_path().string();
      std::string sockPath = exePath + "/launcher.sock";
      Server server(sockPath);

      core::Error error = server.init();
      REQUIRE_FALSE(error);
      error = server.run(2); // use two threads

      boost::shared_ptr<core::http::LocalStreamAsyncClient> client(
               new core::http::LocalStreamAsyncClient(server.ioService(), core::FilePath(sockPath)));
      core::http::Request& request = client->request();
      request.setMethod("GET");
      request.setUri("/pathdoesnotexist");
      request.setHeader("Accept", "application/json");
      request.setHeader("Connection", "close");

      // sign request
      error = server_core::sessions::signRequest(job_launcher::launcherKey(), request, false);
      REQUIRE_FALSE(error);

      // send request
      bool success = false;
      client->execute(boost::bind(ensureResponseCode, _1, core::http::status::NotFound, &success),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      server.stop();
      server.waitUntilStopped();
   }

   test_that("Server will send 401 when no secure cookie specified")
   {
      std::string exePath = boost::filesystem::current_path().string();
      std::string sockPath = exePath + "/launcher.sock";
      Server server(sockPath);

      core::Error error = server.init();
      REQUIRE_FALSE(error);
      error = server.run(2); // use two threads

      boost::shared_ptr<core::http::LocalStreamAsyncClient> client(
               new core::http::LocalStreamAsyncClient(server.ioService(), core::FilePath(sockPath)));
      core::http::Request& request = client->request();
      request.setMethod("GET");
      request.setUri("/jobs");
      request.setHeader("Accept", "application/json");
      request.setHeader("Connection", "close");

      // sign request
      error = server_core::sessions::signRequest(job_launcher::launcherKey(), request, false);
      REQUIRE_FALSE(error);

      // send request
      bool success = false;
      client->execute(boost::bind(ensureResponseCode, _1, core::http::status::Unauthorized, &success),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      server.stop();
      server.waitUntilStopped();
   }

   test_that("Server will send authorized response when valid secure cookie specified")
   {
      REQUIRE_FALSE(core::http::secure_cookie::initialize());

      std::string exePath = boost::filesystem::current_path().string();
      std::string sockPath = exePath + "/launcher.sock";
      Server server(sockPath);

      core::Error error = server.init();
      REQUIRE_FALSE(error);
      error = server.run(2); // use two threads


      boost::shared_ptr<core::http::LocalStreamAsyncClient> client(
               new core::http::LocalStreamAsyncClient(server.ioService(), core::FilePath(sockPath)));
      core::http::Request& request = client->request();
      request.setMethod("GET");
      request.setUri("/info");
      request.setHeader("Accept", "application/json");
      request.setHeader("Connection", "close");

      // create secure cookie
      core::http::Cookie authCookie =
            core::http::secure_cookie::createSecureCookie(kUserIdCookie, "kfeinauer",request,
                                                          boost::posix_time::time_duration(1, 0, 0, 0),
                                                          "/", false, false, false);
      request.setHeader("Cookie", authCookie.cookieHeaderValue());

      // sign request
      error = server_core::sessions::signRequest(job_launcher::launcherKey(), request, false);
      REQUIRE_FALSE(error);

      // initialize plugin manager (so api layer can use PluginManager singleton)
      plugins::pluginManagerRef().reset(new plugins::PluginManager(1, std::vector<boost::shared_ptr<Cluster> >()));
      plugins::pluginManagerRef()->start();

      // send request
      // we expect a service unavailable error (but not unauthorized) because there are no plugins running
      bool success = false;
      client->execute(boost::bind(ensureResponseCode, _1, core::http::status::ServiceUnavailable, &success),
                      boost::bind(handleError, _1, &success));

      // wait for response
      boost::unique_lock<boost::mutex> lock(s_mutex);
      CHECK(s_condition.timed_wait<boost::posix_time::seconds>(lock, boost::posix_time::seconds(5),
                                                               [&](){return success;}));

      // verify that we received the correct status
      CHECK(success);

      server.stop();
      server.waitUntilStopped();

      plugins::pluginManagerRef()->stop();
   }
}

} // namespace job_launcher
} // namespace rstudio
