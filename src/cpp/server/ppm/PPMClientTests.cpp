/*
 * PPMClientTests.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "PPMClient.hpp"

#include <boost/filesystem.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/URL.hpp>
#include <core/FileSerializer.hpp>
#include <core/Log.hpp>

#include <shared_core/json/Json.hpp>

#include <gtest/gtest.h>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace ppm {
static const http::URL kTestUrl("http://localhost:8080");
static const std::string kEmptyRepoJson = "[]";
static const std::string kSingleRepoJson = R"(
   [
      {
         "id": 1,
         "name": "cran",
         "created": "2025-05-15T22:15:22Z",
         "description": "Cran Mirror",
         "type": "R",
         "hidden": false
      }
   ])";
static const std::string kMultipleReposJson = R"(
   [
      {
         "id": 3,
         "name": "cran-hidden",
         "created": "2025-05-15T22:15:22Z",
         "description": "Cran Hidden",
         "type": "R",
         "hidden": true
      },
      {
         "id": 1,
         "name": "cran",
         "created": "2025-05-15T22:15:22Z",
         "description": "Cran Mirror",
         "type": "R",
         "hidden": false
      },
      {
         "id": 2,
         "name": "bioc",
         "created": "2025-05-15T22:15:22Z",
         "description": "Cran Mirror 2",
         "type": "R",
         "hidden": false
      }
   ])";

TEST(PPMClientTest, ListEmptyRepos) 
{
   // Use the test constants
   const core::http::URL& url = kTestUrl;
   const std::string& emptyBody = kEmptyRepoJson; 
   
   PPMClient ppmClient(
      [&](const http::Request& request, http::Response* response)
      { 
         // Check that the request is correct
         EXPECT_TRUE(request.method() == "GET");
         EXPECT_TRUE(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
         EXPECT_TRUE(request.contentType() == "application/json");

         // Can't use assignment directly since Response doesn't have a copy assignment operator
         response->setStatusCode(http::status::Ok);
         response->setBody(emptyBody);
         return Success(); 
      }, url);

   core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
   EXPECT_TRUE(result);
   EXPECT_TRUE(result.value().size() == 0);
}

TEST(PPMClientTest, ListSingleRepo) 
{
   // Use the test constants
   const core::http::URL& url = kTestUrl;
   const std::string& singleRepo = kSingleRepoJson; 
   
   PPMClient ppmClient(
      [&](const http::Request& request, http::Response* response)
      { 
         // Check that the request is correct
         EXPECT_TRUE(request.method() == "GET");
         EXPECT_TRUE(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
         EXPECT_TRUE(request.contentType() == "application/json");

         // Can't use assignment directly since Response doesn't have a copy assignment operator
         response->setStatusCode(http::status::Ok);
         response->setBody(singleRepo);
         return Success(); 
      }, url);

   core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
   EXPECT_TRUE(result);
   EXPECT_TRUE(result.value().size() == 1);
   EXPECT_TRUE(result.value()[0].id == 1);
   EXPECT_TRUE(result.value()[0].name == "cran");
}

TEST(PPMClientTest, ListMultipleReposIgnoresHidden) 
{
   // Use the test constants
   const core::http::URL& url = kTestUrl;
   const std::string& multipleRepos = kMultipleReposJson; 

   PPMClient ppmClient(
      [&](const http::Request& request, http::Response* response)
      { 
         // Check that the request is correct
         EXPECT_TRUE(request.method() == "GET");
         EXPECT_TRUE(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
         EXPECT_TRUE(request.contentType() == "application/json");

         // Can't use assignment directly since Response doesn't have a copy assignment operator
         response->setStatusCode(http::status::Ok);
         response->setBody(multipleRepos);
         return Success(); 
      }, url);

   core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
   EXPECT_TRUE(result);
   std::vector<Repo> results = result.value();
   EXPECT_TRUE(results.size() == 2);
   EXPECT_TRUE(results[0].id == 1);
   EXPECT_TRUE(results[0].name == "cran");
   EXPECT_TRUE(results[1].id == 2);
   EXPECT_TRUE(results[1].name == "bioc");
}

TEST(PPMClientTest, UsesAuthKeyPath) 
{
   // Use the test constants
   const core::http::URL& url = kTestUrl;
   const std::string& emptyBody = kEmptyRepoJson;

   // Create a temporary file for the auth key
   static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
   FilePath authKeyPath = FilePath(tempPath.string() + "/auth-key");
   Error error = core::writeStringToFile(authKeyPath, "dXNlcjpwYXNzd29yZA==");
   EXPECT_FALSE(error);

   PPMClient ppmClient(
      [&](const http::Request& request, http::Response* response)
      { 
         // Check that the request is correct
         EXPECT_TRUE(request.method() == "GET");
         EXPECT_TRUE(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
         EXPECT_TRUE(request.contentType() == "application/json");

         // Check that the Authorization header is set correctly
         // The auth key is base64 encoded as "__token__:dXNlcjpwYXNzd29yZA=="
         EXPECT_TRUE(request.headerValue("Authorization") == "Basic X190b2tlbl9fOmRYTmxjanB3WVhOemQyOXlaQT09");

         // Respond with empty repo list
         response->setStatusCode(http::status::Ok);
         response->setBody(emptyBody);
         return Success(); 
      }, url, authKeyPath);

   core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
   EXPECT_TRUE(result);

   // Clean up
   authKeyPath.removeIfExists();
}

TEST(PPMClientTest, HandlesNonExistentAuthKeyPath)
{
   // Use the test constants
   const core::http::URL& url = kTestUrl;
   const std::string& emptyBody = kEmptyRepoJson;
   
   // Create a file path that doesn't exist
   FilePath nonExistentPath("/path/does/not/exist/auth-key");

   PPMClient ppmClient(
      [&](const http::Request& request, http::Response* response)
      { 
         // Check that the request is correct
         EXPECT_TRUE(request.method() == "GET");
         EXPECT_TRUE(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
         EXPECT_TRUE(request.contentType() == "application/json");

         // Check that the Authorization header is NOT set
         EXPECT_TRUE(request.headerValue("Authorization").empty());

         // Respond with empty repo list
         response->setStatusCode(http::status::Ok);
         response->setBody(emptyBody);
         return Success(); 
      }, url, nonExistentPath);

   core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
   EXPECT_TRUE(result);
}

TEST(PPMClientTest, IPv6HostHeader)
{
   const core::http::URL url("http://[::1]:8080");
   const std::string& emptyBody = kEmptyRepoJson;

   PPMClient ppmClient(
      [&](const http::Request& request, http::Response* response)
      {
         EXPECT_EQ("[::1]:8080", request.headerValue("Host"));

         response->setStatusCode(http::status::Ok);
         response->setBody(emptyBody);
         return Success();
      }, url);

   core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
   EXPECT_TRUE(result);
}

TEST(PPMClientTest, IPv6FullAddressHostHeader)
{
   const core::http::URL url("https://[2001:db8::1]:9443/api");
   const std::string& emptyBody = kEmptyRepoJson;

   PPMClient ppmClient(
      [&](const http::Request& request, http::Response* response)
      {
         EXPECT_EQ("[2001:db8::1]:9443", request.headerValue("Host"));

         response->setStatusCode(http::status::Ok);
         response->setBody(emptyBody);
         return Success();
      }, url);

   core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
   EXPECT_TRUE(result);
}

} // namespace ppm
} // namespace server
} // namespace rstudio
