/*
 * PPMClientTests.hpp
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
#include <core/FileSerializer.hpp>
#include <core/Log.hpp>

#include <shared_core/json/Json.hpp>

#include <tests/TestThat.hpp>


using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace ppm {

test_context("PPMClient Tests")
{     
   http::URL url("http://localhost:8080");
   std::string emptyBody = "[]";
   std::string singleRepo = R"(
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
   std::string multipleRepos = R"(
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


   test_that("Can list empty repos")
   {
      PPMClient ppmClient(
          [&](const http::Request& request, http::Response* response)
          { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
            expect_true(request.contentType() == "application/json");

            // Can't use assignment directly since Response doesn't have a copy assignment operator
            response->setStatusCode(http::status::Ok);
            response->setBody(emptyBody);
            return Success(); 
          }, url);

      core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
      expect_true(result);
      expect_true(result.value().size() == 0);
   }

   test_that("Can list single repo")
   {
      PPMClient ppmClient(
          [&](const http::Request& request, http::Response* response)
          { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
            expect_true(request.contentType() == "application/json");

            // Can't use assignment directly since Response doesn't have a copy assignment operator
            response->setStatusCode(http::status::Ok);
            response->setBody(singleRepo);
            return Success(); 
          }, url);

      core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
      expect_true(result);
      expect_true(result.value().size() == 1);
      expect_true(result.value()[0].id == 1);
      expect_true(result.value()[0].name == "cran");
   }

   test_that("Can list multiple repos - hidden is ignored")
   {
      PPMClient ppmClient(
          [&](const http::Request& request, http::Response* response)
          { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
            expect_true(request.contentType() == "application/json");

            // Can't use assignment directly since Response doesn't have a copy assignment operator
            response->setStatusCode(http::status::Ok);
            response->setBody(multipleRepos);
            return Success(); 
          }, url);

      core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
      expect_true(result);
      std::vector<Repo> results = result.value();
      expect_true(results.size() == 2);
      expect_true(results[0].id == 1);
      expect_true(results[0].name == "cran");
      expect_true(results[1].id == 2);
      expect_true(results[1].name == "bioc");
   }

   test_that("Client properly uses auth key path")
   {
      // Create a temporary file for the auth key
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      FilePath authKeyPath = FilePath(tempPath.string() + "/auth-key");
      Error error = core::writeStringToFile(authKeyPath, "dXNlcjpwYXNzd29yZA==");
      expect_true(!error);

      PPMClient ppmClient(
          [&](const http::Request& request, http::Response* response)
          { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
            expect_true(request.contentType() == "application/json");

            // Check that the Authorization header is set correctly
            // The auth key is base64 encoded as "__token__:dXNlcjpwYXNzd29yZA=="
            expect_true(request.headerValue("Authorization") == "Basic X190b2tlbl9fOmRYTmxjanB3WVhOemQyOXlaQT09");

            // Respond with empty repo list
            response->setStatusCode(http::status::Ok);
            response->setBody(emptyBody);
            return Success(); 
          }, url, authKeyPath);

      core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
      expect_true(result);

      // Clean up
      authKeyPath.removeIfExists();
   }

   test_that("Client handles non-existent auth key path")
   {
      // Create a file path that doesn't exist
      FilePath nonExistentPath("/path/does/not/exist/auth-key");

      PPMClient ppmClient(
         [&](const http::Request& request, http::Response* response)
         { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/repos?type=R");
            expect_true(request.contentType() == "application/json");

            // Check that the Authorization header is NOT set
            expect_true(request.headerValue("Authorization").empty());

            // Respond with empty repo list
            response->setStatusCode(http::status::Ok);
            response->setBody(emptyBody);
            return Success(); 
         }, url, nonExistentPath);

      core::Result<std::vector<Repo>> result = ppmClient.listRepos(kRepositoryTypeR);
      expect_true(result);
   }

   test_that("Status check returns true when service is healthy")
   {
      PPMClient ppmClient(
         [&](const http::Request& request, http::Response* response)
         { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/status");
            expect_true(request.contentType() == "application/json");
            
            // Return 200 OK for healthy service
            response->setStatusCode(http::status::Ok);
            response->setBody(R"({"status":"OK"})");
            return Success(); 
         }, url);

      core::Result<bool> result = ppmClient.statusCheck();
      expect_true(result);
      expect_true(result.value());
   }

   test_that("Status check returns error when service returns non-200 status code")
   {
      PPMClient ppmClient(
         [&](const http::Request& request, http::Response* response)
         { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/status");
            expect_true(request.contentType() == "application/json");
            
            // Return error status
            response->setStatusCode(http::status::ServiceUnavailable);
            response->setBody(R"({"error":"Service unavailable"})");
            return Success(); 
         }, url);

      core::Result<bool> result = ppmClient.statusCheck();
      expect_false(result);
   }

   test_that("Status check returns error when connection fails")
   {
      PPMClient ppmClient(
         [&](const http::Request& request, http::Response* response)
         { 
            // Simulate connection failure
            return systemError(boost::system::errc::connection_refused, ERROR_LOCATION);
         }, url);

      core::Result<bool> result = ppmClient.statusCheck();
      expect_false(result);
   }

   test_that("Status check correctly sends auth token when available")
   {
      // Create a temporary file for the auth key
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      FilePath authKeyPath = FilePath(tempPath.string() + "/auth-key");
      Error error = core::writeStringToFile(authKeyPath, "dXNlcjpwYXNzd29yZA==");
      expect_true(!error);

      PPMClient ppmClient(
         [&](const http::Request& request, http::Response* response)
         { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/status");
            expect_true(request.contentType() == "application/json");

            // Check that the Authorization header is set correctly
            expect_true(request.headerValue("Authorization") == "Basic X190b2tlbl9fOmRYTmxjanB3WVhOemQyOXlaQT09");
            
            // Return 200 OK
            response->setStatusCode(http::status::Ok);
            response->setBody(R"({"status":"OK"})");
            return Success(); 
         }, url, authKeyPath);

      core::Result<bool> result = ppmClient.statusCheck();
      expect_true(result);
      expect_true(result.value());

      // Clean up
      authKeyPath.removeIfExists();
   }

   test_that("Status check handles non-existent auth key path")
   {
      // Create a file path that doesn't exist
      FilePath nonExistentPath("/path/does/not/exist/auth-key");

      PPMClient ppmClient(
         [&](const http::Request& request, http::Response* response)
         { 
            // Check that the request is correct
            expect_true(request.method() == "GET");
            expect_true(request.uri() == url.absoluteURL() + "/__api__/status");
            expect_true(request.contentType() == "application/json");

            // Check that the Authorization header is NOT set
            expect_true(request.headerValue("Authorization").empty());
            
            // Return 200 OK
            response->setStatusCode(http::status::Ok);
            response->setBody(R"({"status":"OK"})");
            return Success(); 
         }, url, nonExistentPath);

      core::Result<bool> result = ppmClient.statusCheck();
      expect_true(result);
      expect_true(result.value());
   }
}


} // namespace ppm
} // namespace server
} // namespace rstudio