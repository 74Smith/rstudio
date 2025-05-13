/*
 * AuditedJobsRpcTests.cpp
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

#include <tests/TestThat.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>

#include "AuditedJobsRpc.hpp"

#include "../test_mocks/MockAsyncConnection.hpp"

using namespace rstudio::core;
using namespace rstudio::server::test_mocks;

namespace rstudio {
namespace server {
namespace audited_jobs {

namespace {

class MockAuditedJobStore : public IAuditedJobStore
{
 public:
   virtual ~MockAuditedJobStore() = default;

   std::map<int, std::vector<AuditedJob>> listUsersJobsPaginatedJobs;
   Error listUsersJobsPaginatedError{Success()};
   int listUsersJobsPaginatedUserId{0};
   int listUsersJobsPaginatedOffset{0};
   int listUsersJobsPaginatedLimit{0};
   virtual Result<std::vector<AuditedJob>> listUsersJobsPaginated(const int userId,
                                                                  const int offset,
                                                                  const int limit) override
   {
      if (listUsersJobsPaginatedError)
         return Unexpected(listUsersJobsPaginatedError);

      listUsersJobsPaginatedUserId = userId;
      listUsersJobsPaginatedOffset = offset;
      listUsersJobsPaginatedLimit = limit;

      auto it = listUsersJobsPaginatedJobs.find(userId);

      // if no jobs exist for a user, return an empty vector
      if (it == listUsersJobsPaginatedJobs.end())
      {
         return std::vector<AuditedJob>();
      }

      // if the offset is greater than the number of jobs, return an empty vector
      if (offset >= static_cast<int>(it->second.size()))
      {
         return std::vector<AuditedJob>();
      }

      // if the limit is greater than remaining jobs after the offset,
      // set adjustedLimit to remaining jobs
      int adjustedLimit = limit;
      if (adjustedLimit > static_cast<int>(it->second.size()) - offset)
      {
         adjustedLimit = static_cast<int>(it->second.size()) - offset;
      }
      
      if (adjustedLimit <= 0)
      {
         return std::vector<AuditedJob>();
      }

      // return the jobs from the offset to the limit
      auto start = it->second.begin() + offset;
      auto end = start + adjustedLimit;
      std::vector<AuditedJob> result(start, end);
      return result;
   }

   virtual Result<AuditedJob> createJob(const std::string& auditedJobId,
                                        const std::string& launcherJobId,
                                        const std::string& userName,
                                        const std::string& storageUri) override
   {
      return AuditedJob();
   }
   virtual Result<AuditedJob> processJob(std::string id, std::string launcherData) override
   {
      return AuditedJob();
   }
   virtual Result<AuditedJob> completeJob(std::string id) override
   {
      return AuditedJob();
   }
   virtual core::Error deleteJob(const std::string id) override
   {
      return Success();
   }
   virtual Result<std::vector<AuditedJob>> listUsersJobs(int userId) override
   {
      return listUsersJobsPaginated(userId, 0, 0);
   }
   virtual Result<std::vector<AuditedJob>> listDeletableJobs(int daysOld) override
   {
      return std::vector<AuditedJob>();
   }
   virtual Result<boost::optional<AuditedJob>> getJobById(
       const std::string& id,
       const std::string withOwnerUsername = "") override
   {
      return boost::none;
   }
   virtual Result<boost::optional<AuditedJob>> getJobByLauncherJobId(
       const std::string& launcherJobId) override
   {
      return boost::none;
   }

};

std::vector<AuditedJob> createAuditedJobs(int count, int userId)
{
   std::vector<AuditedJob> jobs;
   for (int i = 0; i < count; ++i)
   {
      AuditedJob job;
      job.id = "audited-id-" + std::to_string(i);
      job.status = AuditedJobStatus::COMPLETED;
      job.userId = userId;
      job.launcherJobId = "launcher-id-" + std::to_string(i);
      job.launcherData = R"({
         "id": ")" + job.launcherJobId + R"(",
         "exe": "/usr/bin/launcher",
         "args": ["--launcher-flag", "launcher-value"],
         "stdin": ""
      })";
      job.storageUri = "/var/lib/rstudio-server/audited_jobs/" + job.id;
      job.createdTime = boost::posix_time::microsec_clock::universal_time();
      jobs.push_back(job);
   }
   return jobs;
}

} // anonymous namespace

test_context("Audited Jobs RPC tests")
{
   test_that("get_completed_audited_jobs returns the correct jobs")
   {
      // Create the request
      http::Request request;
      request.setBody(
          R"({
            "method": "/get_completed_audited_jobs",
            "params": []
         })");
      auto connection = boost::make_shared<MockAsyncConnection>(request);

      // Set up the mock jobs store
      MockAuditedJobStore store;
      store.listUsersJobsPaginatedJobs = {
          {1, createAuditedJobs(2 /* number of jobs*/, 1 /* userId*/)}
      };

      // Call the handler
      getCompletedAuditedJobsForUserId(1, "user1", connection, store);
      expect_equal(store.listUsersJobsPaginatedUserId, 1);
      expect_equal(store.listUsersJobsPaginatedOffset, 0);
      expect_equal(store.listUsersJobsPaginatedLimit, 10);

      // Verify the response
      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse jsonRpcResponse;
      const auto success = json::JsonRpcResponse::parse(
          connection->response().body(), &jsonRpcResponse);
      expect_true(success);
      expect_true(jsonRpcResponse.result().isBool());
      expect_equal(jsonRpcResponse.result().getBool(), true);
      expect_true(jsonRpcResponse.hasField("audited_jobs"));
      json::Array auditedJobsArray;
      jsonRpcResponse.getField("audited_jobs", &auditedJobsArray);
      expect_equal(auditedJobsArray.getSize(), 2);
   }

   test_that("get_completed_audited_jobs returns an empty list if the user has no jobs")
   {
      // Create the request
      http::Request request;
      request.setBody(
          R"({
            "method": "/get_completed_audited_jobs",
            "params": []
         })");
      auto connection = boost::make_shared<MockAsyncConnection>(request);

      // Set up the mock jobs store
      MockAuditedJobStore store;
      store.listUsersJobsPaginatedJobs = {
          {1, createAuditedJobs(0 /* number of jobs*/, 1 /* userId*/)}
      };

      // Call the handler
      getCompletedAuditedJobsForUserId(1, "user1", connection, store);

      // Verify the response
      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse jsonRpcResponse;
      const auto success = json::JsonRpcResponse::parse(
          connection->response().body(), &jsonRpcResponse);
      expect_true(success);
      expect_true(jsonRpcResponse.result().isBool());
      expect_equal(jsonRpcResponse.result().getBool(), true);
      expect_true(jsonRpcResponse.hasField("audited_jobs"));
      json::Array auditedJobsArray;
      jsonRpcResponse.getField("audited_jobs", &auditedJobsArray);
      expect_equal(auditedJobsArray.getSize(), 0);
   }

   test_that("get_completed_audited_jobs returns an error if the store returns an error")
   {
      // Create the request
      http::Request request;
      request.setBody(
          R"({
            "method": "/get_completed_audited_jobs",
            "params": []
         })");
      auto connection = boost::make_shared<MockAsyncConnection>(request);

      // Set up the mock jobs store and error response
      MockAuditedJobStore store;
      Error expectedError = Error(json::errc::ExecutionError, ERROR_LOCATION);
      store.listUsersJobsPaginatedError = expectedError;
      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(expectedError);

      // Call the handler
      getCompletedAuditedJobsForUserId(1, "user1", connection, store);

      // Verify the response
      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse jsonRpcResponse;
      const auto success = json::JsonRpcResponse::parse(
          connection->response().body(), &jsonRpcResponse);
      expect_true(success);
      expect_true(jsonRpcResponse.error().isObject());
      expect_equal(jsonRpcResponse.error().getObject()["code"],
                   expectedResponse.error().getObject()["code"]);
   }

   test_that("get_completed_audited_jobs using offset and limit params")
   {
      // Create the request
      http::Request request;
      request.setBody(
          R"({
            "method": "/get_completed_audited_jobs",
            "params": [
               {
                  "offset": 0,
                  "limit": 2
               }
            ]
         })");
      auto connection = boost::make_shared<MockAsyncConnection>(request);

      // Set up the mock jobs store
      MockAuditedJobStore store;
      store.listUsersJobsPaginatedJobs = {
          {1, createAuditedJobs(3 /* number of jobs*/, 1 /* userId*/)}
      };

      // Call the handler to get the first set of jobs
      getCompletedAuditedJobsForUserId(1, "user1", connection, store);
      expect_equal(store.listUsersJobsPaginatedUserId, 1);
      expect_equal(store.listUsersJobsPaginatedOffset, 0);
      expect_equal(store.listUsersJobsPaginatedLimit, 2);

      // Verify the response
      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse jsonRpcResponse1;
      const auto success1 = json::JsonRpcResponse::parse(
          connection->response().body(), &jsonRpcResponse1);
      expect_true(success1);
      expect_true(jsonRpcResponse1.result().isBool());
      expect_equal(jsonRpcResponse1.result().getBool(), true);
      expect_true(jsonRpcResponse1.hasField("audited_jobs"));
      json::Array auditedJobsArray1;
      jsonRpcResponse1.getField("audited_jobs", &auditedJobsArray1);
      expect_equal(auditedJobsArray1.getSize(), 2);

      // Verify corrects jobs were returned
      json::Value valueJob1 = auditedJobsArray1.getValueAt(0);
      expect_true(valueJob1.isObject());
      json::Object job1 = valueJob1.getObject();
      expect_equal(job1["id"].getString(), "audited-id-0");
      json::Value valueJob2 = auditedJobsArray1.getValueAt(1);  
      expect_true(valueJob2.isObject());
      json::Object job2 = valueJob2.getObject();
      expect_equal(job2["id"].getString(), "audited-id-1");

      // Make another request with the offset
      request.setBody(
          R"({
            "method": "/get_completed_audited_jobs",
            "params": [
               {
                  "offset": 2,
                  "limit": 2
               }
            ]
         })");
      connection = boost::make_shared<MockAsyncConnection>(request);

      // Call the handler to get the second set of jobs
      getCompletedAuditedJobsForUserId(1, "user1", connection, store);
      expect_equal(store.listUsersJobsPaginatedUserId, 1);
      expect_equal(store.listUsersJobsPaginatedOffset, 2);
      expect_equal(store.listUsersJobsPaginatedLimit, 2);

      // Verify the response
      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse jsonRpcResponse2;
      const auto success2 = json::JsonRpcResponse::parse(
          connection->response().body(), &jsonRpcResponse2);
      expect_true(success2);
      expect_true(jsonRpcResponse2.result().isBool());
      expect_equal(jsonRpcResponse2.result().getBool(), true);
      expect_true(jsonRpcResponse2.hasField("audited_jobs"));
      json::Array auditedJobsArray2;
      jsonRpcResponse2.getField("audited_jobs", &auditedJobsArray2);
      expect_equal(auditedJobsArray2.getSize(), 1);

      // Verify the final job was returned
      json::Value valueJob3 = auditedJobsArray2.getValueAt(0);
      expect_true(valueJob3.isObject());
      json::Object job3 = valueJob3.getObject();
      expect_equal(job3["id"].getString(), "audited-id-2");
   }

   test_that("get_completed_audited_jobs returns error if offset param is invalid")
   {
      // Create the request
      http::Request request;
      request.setBody(
          R"({
            "method": "/get_completed_audited_jobs",
            "params": [
               {
                  "offset": -1,
                  "limit": 2
               }
            ]
         })");
      auto connection = boost::make_shared<MockAsyncConnection>(request);

      // Set up the mock jobs store and expected error
      MockAuditedJobStore store;
      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(Error(json::errc::ParamInvalid, "Invalid offset parameter for get_completed_audited_jobs request ( -1), must be a non-negative integer.", ERROR_LOCATION));

      // Call the handler
      getCompletedAuditedJobsForUserId(1, "user1", connection, store);

      // Verify the response
      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse jsonRpcResponse;
      const auto success = json::JsonRpcResponse::parse(
          connection->response().body(), &jsonRpcResponse);
      expect_true(success);
      expect_true(jsonRpcResponse.error().isObject());
      expect_equal(jsonRpcResponse.error().getObject()["code"],
                   expectedResponse.error().getObject()["code"]);
   }

   test_that("get_completed_audited_jobs returns error if limit param is invalid")
   {
      // Create the request
      http::Request request;
      request.setBody(
          R"({
            "method": "/get_completed_audited_jobs",
            "params": [
               {
                  "offset": 0,
                  "limit": 0
               }
            ]
         })");
      auto connection = boost::make_shared<MockAsyncConnection>(request);

      // Set up the mock jobs store and expected error
      MockAuditedJobStore store;
      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(Error(json::errc::ParamInvalid, ERROR_LOCATION));

      // Call the handler
      getCompletedAuditedJobsForUserId(1, "user1", connection, store);

      // Verify the response
      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse jsonRpcResponse;
      const auto success = json::JsonRpcResponse::parse(
          connection->response().body(), &jsonRpcResponse);
      expect_true(success);
      expect_true(jsonRpcResponse.error().isObject());
      expect_equal(jsonRpcResponse.error().getObject()["code"],
                   expectedResponse.error().getObject()["code"]);
   }

   test_that("get_completed_audited_jobs returns only completed jobs")
   {
      // Create the request
      http::Request request;
      request.setBody(
          R"({
            "method": "/get_completed_audited_jobs",
            "params": []
         })");
      auto connection = boost::make_shared<MockAsyncConnection>(request);

      // Set up the mock jobs store
      MockAuditedJobStore store;
      store.listUsersJobsPaginatedJobs = {
          {1, createAuditedJobs(2 /* number of jobs*/, 1 /* userId*/)}
      };
      store.listUsersJobsPaginatedJobs[1][0].status = AuditedJobStatus::PENDING;

      // Call the handler
      getCompletedAuditedJobsForUserId(1, "user1", connection, store);
   
      // Verify the response
      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse jsonRpcResponse;
      const auto success = json::JsonRpcResponse::parse(
          connection->response().body(), &jsonRpcResponse);
      expect_true(success);
      expect_true(jsonRpcResponse.result().isBool());
      expect_equal(jsonRpcResponse.result().getBool(), true);
      expect_true(jsonRpcResponse.hasField("audited_jobs"));
      json::Array auditedJobsArray;
      jsonRpcResponse.getField("audited_jobs", &auditedJobsArray);
      expect_equal(auditedJobsArray.getSize(), 1);
      json::Value valueJob1 = auditedJobsArray.getValueAt(0);
      expect_true(valueJob1.isObject());
      json::Object job1 = valueJob1.getObject();
      expect_equal(job1["id"].getString(), "audited-id-1");
   }
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
