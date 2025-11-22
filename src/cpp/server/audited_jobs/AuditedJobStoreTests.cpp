/*
* AuditedJobStoreTests.cpp
*
* Copyright (C) 2023 by Posit Software, PBC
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

#include <core/Database.hpp>
#include <boost/filesystem.hpp>
#include <tests/vendor/catch.hpp>

#include "AuditedJobStore.hpp"
#include "../ServerDatabaseTests.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace audited_jobs {

int TEST_USER_ID = 1;
std::string TEST_USER_NAME = "test-user";

boost::shared_ptr<IConnection> getTestDatabaseConnection()
{
   // By default these tests run using sqlite but if the RSTUDIO_TEST_DATABASE_PROVIDER is set to postgresql
   // then we use that instead. The initializePostgresqlDatabase call also looks for a number of environment
   // variables to be set. If using dev containers locally a postgres database can be setup in your config.toml
   // and the environment variables can be pass in on the command line when running the tests. For example,
   // 
   // RSTUDIO_TEST_DB_NAME=rstudio RSTUDIO_TEST_DATABASE_PROVIDER=postgresql RSTUDIO_TEST_DB_HOST=postgresql RSTUDIO_TEST_DB_USER=username RSTUDIO_TEST_DB_PASS=password ./rserver-tests  "AuditedJobStore*"
   const char* dbProvider = std::getenv("RSTUDIO_TEST_DATABASE_PROVIDER");
   if (dbProvider != nullptr && std::string(dbProvider) == std::string("postgresql")) {
      static boost::shared_ptr<IConnection> connection = rstudio::server::test::initializePostgresqlDatabase();
      return connection;
   } else {
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      static FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string()).completeChildPath("audited-job-store-test.sqlite");
      static boost::shared_ptr<IConnection> connection = rstudio::server::test::initializeSQLiteDatabase(dbPath);
      return connection;
   }
}

Error addTestUser(const int userId = TEST_USER_ID,
                  std::string userName = TEST_USER_NAME,
                  std::string posixName = TEST_USER_NAME)
{
   boost::shared_ptr<core::database::IConnection> connection =
       getTestDatabaseConnection();

   Query insertQuery = connection->query(
      "INSERT INTO licensed_users (id, user_name, user_id, locked, last_sign_in, is_admin, email, posix_name, display_name, shadow, homedir) "
      "VALUES (:id, :testUserName, 1, CAST(0 AS BOOLEAN), '', CAST(0 AS BOOLEAN), '', :testPosixName, 'Test User', '', '')")
      .withInput(userId)
      .withInput(userName)
      .withInput(posixName);
   
   Error error = connection->execute(insertQuery);
   if (error)
   {
      return error;
   }

   return Success();
}

void setupDb()
{
   auto connection = getTestDatabaseConnection();
   connection->executeStr("DELETE FROM audited_jobs");
   connection->executeStr("DELETE FROM licensed_users");

   Error error = addTestUser();
   if (error)
   {
      FAIL(error.asString());
   }
}

TEST_CASE("AuditedJobStore tests - create job fails if user does not exist") 
{
   setupDb();

   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, "fake_user", storageUri);

   if (result)
   {
      FAIL("Expected error but got audited job: " + result.value().id);
   }

   REQUIRE(result.error().getMessage() == "User fake_user does not exist");
}

TEST_CASE("AuditedJobStore tests - createJob creates a job successfully")
{
   setupDb();

   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {  
      fmt::print(result.error().getLocation().asString());
      FAIL(result.error().asString());
   }

   auto job = result.value();
   REQUIRE(job.status == AuditedJobStatus::PENDING);
   REQUIRE(job.userId == TEST_USER_ID);
   REQUIRE(job.launcherJobId == launcherJobId);
   REQUIRE(job.launcherData.has_value() == false);
   REQUIRE(job.storageUri.has_value() == true);

   auto getJobResult = store.getJobById(job.id);
   if (!getJobResult)
   {
      FAIL(getJobResult.error().asString());
   }
   AuditedJob getJob = getJobResult.value().value();
   REQUIRE(getJob.id == job.id);
}

TEST_CASE("AuditedJobStore tests - deleteJob deletes the job successfully")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   core::Result<AuditedJob> result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto job = result.value();
   Error deleteResult = store.deleteJob(job.id);
   if (deleteResult)
   {  
      FAIL(deleteResult.asString());
   }

   core::Result<boost::optional<AuditedJob>> resultGetJob = store.getJobById(job.id);
   if (!resultGetJob)
   {
      FAIL(resultGetJob.error().asString());
   }

   boost::optional<AuditedJob> maybeJob = resultGetJob.value();
   REQUIRE_FALSE(maybeJob.has_value());
}

TEST_CASE("AuditedJobStore tests - deleteJob with invalid job id fails")
{
   setupDb(); 

   AuditedJobStore store(getTestDatabaseConnection);

   Error deleteResult = store.deleteJob("d605ba5b-9909-40b5-83c2-675d407eebbd");
   if (deleteResult)
   {
      FAIL(deleteResult.asString());
   }
   
   SUCCEED();
}

TEST_CASE("AuditedJobStore tests - getJobById returns the correct job")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto job = result.value();
   auto getJobResult = store.getJobById(job.id);
   if (!getJobResult)
   {
      FAIL(getJobResult.error().asString());
   }
   auto maybeJob = getJobResult.value();

   REQUIRE(maybeJob.has_value());
   auto jobBack = maybeJob.value();
   REQUIRE(jobBack.id == job.id);
   REQUIRE(jobBack.status == job.status);
   REQUIRE(jobBack.userId == job.userId);
   REQUIRE(jobBack.launcherJobId == job.launcherJobId);
   REQUIRE(jobBack.launcherData == job.launcherData);
   REQUIRE(jobBack.storageUri == job.storageUri);
   REQUIRE(jobBack.createdTime == job.createdTime);
}

TEST_CASE("AuditedJobStore tests - getJobById returns null like object if job doesn't exist")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   auto getJobResult = store.getJobById("d605ba5b-9909-40b5-83c2-675d407eebbd");
   if (!getJobResult)
   {
      FAIL(getJobResult.error().asString());
   }

   auto maybeJob = getJobResult.value();
   REQUIRE_FALSE(maybeJob.has_value());
}

TEST_CASE("AuditedJobStore tests - getJobById returns the correct job with owner username")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";
   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto job = result.value();
   auto getJobResult = store.getJobById(job.id, TEST_USER_NAME);
   if (!getJobResult)
   {
      FAIL(getJobResult.error().asString());
   }
   auto maybeJob = getJobResult.value();

   REQUIRE(maybeJob.has_value());
   auto jobBack = maybeJob.value();
   REQUIRE(jobBack.id == job.id);
   REQUIRE(jobBack.status == job.status);
   REQUIRE(jobBack.userId == job.userId);
   REQUIRE(jobBack.launcherJobId == job.launcherJobId);
   REQUIRE(jobBack.launcherData == job.launcherData);
   REQUIRE(jobBack.storageUri == job.storageUri);
   REQUIRE(jobBack.createdTime == job.createdTime);
}

TEST_CASE("AuditedJobStore tests - getJobById returns the correct job with "
          "owner posix name (username does not match)")
{
   setupDb();
   const int testUserId = 2;
   const std::string testUserPosixName = "test-user-2";
   addTestUser(testUserId, testUserPosixName + "@posit.co", "test-user-2");
   AuditedJobStore store(getTestDatabaseConnection);

   const std::string launcherJobId = "launcher-job-1";
   const std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(),
                                 launcherJobId,
                                 testUserPosixName,
                                 storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto job = result.value();
   auto getJobResult = store.getJobById(job.id, testUserPosixName);
   if (!getJobResult)
   {
      FAIL(getJobResult.error().asString());
   }
   auto maybeJob = getJobResult.value();

   REQUIRE(maybeJob.has_value());
   auto jobBack = maybeJob.value();
   REQUIRE(jobBack.id == job.id);
}

TEST_CASE("AuditedJobStore tests - getJobById returns null if owner username does not match")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";
   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto job = result.value();
   auto getJobResult = store.getJobById(job.id, "non-existent-user");
   if (!getJobResult)
   {
      FAIL(getJobResult.error().asString());
   }
   auto maybeJob = getJobResult.value();

   REQUIRE_FALSE(maybeJob.has_value());
}

TEST_CASE("AuditedJobStore tests - listUsersJobs with no jobs returns an empty list")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   auto jobsResult = store.listUsersJobs(1);
   if (!jobsResult)
   {
      FAIL(jobsResult.error().asString());
   }

   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 0);
}

TEST_CASE("AuditedJobStore tests - listUsersJobs does not return jobs for other users")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto jobsResult = store.listUsersJobs(2);
   REQUIRE(jobsResult);
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 0);
}

TEST_CASE("AuditedJobStore tests - listUsersJobs returns jobs for the correct user")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto jobsResult = store.listUsersJobs(TEST_USER_ID);
   REQUIRE(jobsResult);
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 1);
}

TEST_CASE("AuditedJobStore tests - listUsersJobsPaginated with no jobs returns an empty list")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   auto jobsResult = store.listUsersJobsPaginated(1, 0, 10);
   if (!jobsResult)
   {
      FAIL(jobsResult.error().asString());
   }

   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 0);
}

TEST_CASE("AuditedJobStore tests - listUsersJobsPaginated does not return jobs for other users")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto jobsResult = store.listUsersJobsPaginated(2, 0, 10);
   REQUIRE(jobsResult);
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 0);
}

TEST_CASE("AuditedJobStore tests - listUsersJobsPaginated returns jobs for the correct user")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto jobsResult = store.listUsersJobsPaginated(TEST_USER_ID, 0, 10);
   REQUIRE(jobsResult);
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 1);
}

TEST_CASE("AuditedJobStore tests - listUsersJobsPaginated returns jobs for the correct user with limit")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId1 = "launcher-job-1";
   std::string launcherJobId2 = "launcher-job-2";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result1 = store.createJob(core::system::generateUuid(), launcherJobId1, TEST_USER_NAME, storageUri);
   if (!result1)
   {
      FAIL(result1.error().asString());
   }

   auto result2 = store.createJob(core::system::generateUuid(), launcherJobId2, TEST_USER_NAME, storageUri);
   if (!result2)
   {
      FAIL(result2.error().asString());
   }

   auto jobsResult = store.listUsersJobsPaginated(TEST_USER_ID, 0, 1);
   REQUIRE(jobsResult);
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 1);
}

TEST_CASE("AuditedJobStore tests - listUsersJobsPaginated returns jobs for the correct user with offset")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId1 = "launcher-job-1";
   std::string launcherJobId2 = "launcher-job-2";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result1 = store.createJob(core::system::generateUuid(), launcherJobId1, TEST_USER_NAME, storageUri);
   if (!result1)
   {
      FAIL(result1.error().asString());
   }

   auto result2 = store.createJob(core::system::generateUuid(), launcherJobId2, TEST_USER_NAME, storageUri);
   if (!result2)
   {
      FAIL(result2.error().asString());
   }

   auto jobsResult = store.listUsersJobsPaginated(TEST_USER_ID, 1, 10);
   REQUIRE(jobsResult);
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 1);
}

TEST_CASE("AuditedJobStore tests - listDeletableJobs returns correct jobs")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   // Create a job that is deletable
   std::string launcherJobId1 = "launcher-job-1";
   std::string launcherJobId2 = "launcher-job-2";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result1 = store.createJob(core::system::generateUuid(), launcherJobId1, TEST_USER_NAME, storageUri);
   if (!result1)
   {
      FAIL(result1.error().asString());
   }

   // update created in the database to be 1 day in the past
   auto job = result1.value();
   auto connection = getTestDatabaseConnection();
   std::string updateSQL = connection->driver() == Driver::Sqlite ?
      "UPDATE audited_jobs SET created = datetime('now', '-25 hours') WHERE id = :id" :
      "UPDATE audited_jobs SET created = CURRENT_TIMESTAMP - INTERVAL '25 hours' WHERE id = :id";
   
   auto result2 = store.createJob(core::system::generateUuid(), launcherJobId2, TEST_USER_NAME, storageUri);
   if (!result2)
   {
      FAIL(result2.error().asString());
   }


   Query updateQuery = connection->query(updateSQL).withInput(job.id);
   Error updateError = connection->execute(updateQuery);
   if (updateError)
   {
      FAIL(updateError.asString());
   }

   auto jobsResult = store.listDeletableJobs(1);
   if (!jobsResult)
   {
      FAIL(jobsResult.error().asString());
   }
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 1);
   // Check that the returned job is the old one (launcher-job-1), regardless of order
   bool foundOldJob = false;
   for (const auto& job : jobs)
   {
      if (job.launcherJobId == launcherJobId1)
      {
         foundOldJob = true;
         break;
      }
   }
   REQUIRE(foundOldJob);
}

TEST_CASE("AuditedJobStore tests - listDeletableJobs returns correct jobs with 0 days old")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   // Create a job that is deletable
   std::string launcherJobId1 = "launcher-job-1";
   std::string launcherJobId2 = "launcher-job-2";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result1 = store.createJob(core::system::generateUuid(), launcherJobId1, TEST_USER_NAME, storageUri);
   if (!result1)
   {
      FAIL(result1.error().asString());
   }

   // update created in the database to be 1 day in the past
   auto job = result1.value();
   auto connection = getTestDatabaseConnection();
   std::string updateSQL = connection->driver() == Driver::Sqlite ?
      "UPDATE audited_jobs SET created = datetime('now', '-1 minute') WHERE id = :id" :
      "UPDATE audited_jobs SET created = CURRENT_TIMESTAMP - INTERVAL '1 minute' WHERE id = :id";
   
   auto result2 = store.createJob(core::system::generateUuid(), launcherJobId2, TEST_USER_NAME, storageUri);
   if (!result2)
   {
      FAIL(result2.error().asString());
   }


   Query updateQuery = connection->query(updateSQL).withInput(job.id);
   Error updateError = connection->execute(updateQuery);
   if (updateError)
   {
      FAIL(updateError.asString());
   }

   auto jobsResult = store.listDeletableJobs(0);
   if (!jobsResult)
   {
      FAIL(jobsResult.error().asString());
   }
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 2);
   // Check that both jobs are present, regardless of order
   bool foundJob1 = false;
   bool foundJob2 = false;
   for (const auto& job : jobs)
   {
      if (job.launcherJobId == launcherJobId1)
         foundJob1 = true;
      if (job.launcherJobId == launcherJobId2)
         foundJob2 = true;
   }
   REQUIRE(foundJob1);
   REQUIRE(foundJob2);
}

TEST_CASE("AuditedJobStore tests - listDeletableJobs returns no jobs correctly")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   auto jobsResult = store.listDeletableJobs(0);
   if (!jobsResult)
   {
      FAIL(jobsResult.error().asString());
   }
   auto jobs = jobsResult.value();
   REQUIRE(jobs.size() == 0);
}

TEST_CASE("AuditedJobStore tests - processJob successful job works")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);
   
   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto job = result.value();
   std::string launcherData = "{\"key\": \"value\"}";
   auto updateResult = store.processJob(job.id, launcherData);
   if (!updateResult)
   {
      FAIL(updateResult.error().asString());
   }

   auto updatedJob = updateResult.value();
   REQUIRE(updatedJob.status == AuditedJobStatus::PROCESSING);
   REQUIRE(updatedJob.launcherData.has_value());
   REQUIRE(updatedJob.launcherData.value() == "{\"key\": \"value\"}");
   REQUIRE(updatedJob.storageUri.has_value());
   REQUIRE(updatedJob.storageUri.value() == "file:///tmp/audited-job-store-test");
}

TEST_CASE("AuditedJobStore tests - processJob with invalid job id fails")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherData = "{\"key\": \"value\"}";
   auto updateResult = store.processJob("invalid-id", launcherData);
   REQUIRE_FALSE(updateResult);
}

TEST_CASE("AuditedJobStore tests - completeJob updates job status to COMPLETED")
{
   setupDb();
   AuditedJobStore store(getTestDatabaseConnection);

   // Create a job
   std::string launcherJobId = "launcher-job-1";
   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   if (!result)
   {
      FAIL(result.error().asString());
   }

   auto job = result.value();

   auto completeResult = store.completeJob(job.id);
   if (!completeResult)
   {
      FAIL(completeResult.error().asString());
   }

   // Verify the job status is updated to COMPLETED
   auto updatedJobResult = store.getJobById(job.id);
   if (!updatedJobResult)
   {
      FAIL(updatedJobResult.error().asString());
   }

   auto maybeUpdatedJob = updatedJobResult.value();
   REQUIRE(maybeUpdatedJob.has_value());
   auto updatedJob = maybeUpdatedJob.value();

   REQUIRE(updatedJob.status == AuditedJobStatus::COMPLETED);
   REQUIRE(updatedJob.storageUri.has_value());
   REQUIRE(updatedJob.storageUri.value() == "file:///tmp/audited-job-store-test");
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
