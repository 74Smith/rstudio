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

#include <gtest/gtest.h>
#include <core/Database.hpp>
#include <boost/filesystem.hpp>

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
      static auto connectionResult = rstudio::server::test::initializePostgresqlDatabase();
      EXPECT_TRUE(connectionResult);
      static boost::shared_ptr<IConnection> connection = connectionResult.value();
      return connection;
   } else {
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      static FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string()).completeChildPath("audited-job-store-test.sqlite");
      static auto connectionResult = rstudio::server::test::initializeSQLiteDatabase(dbPath);
      EXPECT_TRUE(connectionResult);
      static boost::shared_ptr<IConnection> connection = connectionResult.value();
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
      "VALUES (:id, :testUserName, 1, 0, '', 0, '', :testPosixName, 'Test User', '', '')")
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
      FAIL() << error.asString();
   }
}

class AuditedJobStoreTest : public ::testing::Test {
protected:
   void SetUp() override {
      setupDb();
   }
};


TEST_F(AuditedJobStoreTest, CreateJobFailsIfUserDoesNotExist) 
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, "fake_user", storageUri);

   ASSERT_FALSE(result) << "Expected error but got audited job: " + result.value().id;
   EXPECT_EQ(result.error().getMessage(), "User fake_user does not exist");
}


TEST_F(AuditedJobStoreTest, CreateJobCreatesJobSuccessfully)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto job = result.value();
   EXPECT_EQ(job.status, AuditedJobStatus::PENDING);
   EXPECT_EQ(job.userId, TEST_USER_ID);
   EXPECT_EQ(job.launcherJobId, launcherJobId);
   EXPECT_FALSE(job.launcherData.has_value());
   EXPECT_TRUE(job.storageUri.has_value());

   auto getJobResult = store.getJobById(job.id);
   ASSERT_TRUE(getJobResult) << getJobResult.error().asString();
   AuditedJob getJob = getJobResult.value().value();
   EXPECT_EQ(getJob.id, job.id);
}


TEST_F(AuditedJobStoreTest, DeleteJobDeletesJobSuccessfully)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   core::Result<AuditedJob> result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto job = result.value();
   Error deleteResult = store.deleteJob(job.id);
   ASSERT_FALSE(deleteResult) << deleteResult.asString();

   core::Result<boost::optional<AuditedJob>> resultGetJob = store.getJobById(job.id);
   ASSERT_TRUE(resultGetJob) << resultGetJob.error().asString();

   boost::optional<AuditedJob> maybeJob = resultGetJob.value();
   EXPECT_FALSE(maybeJob.has_value());
}


TEST_F(AuditedJobStoreTest, DeleteJobWithInvalidJobIdFails)
{
   AuditedJobStore store(getTestDatabaseConnection);

   Error deleteResult = store.deleteJob("d605ba5b-9909-40b5-83c2-675d407eebbd");
   EXPECT_FALSE(deleteResult) << deleteResult.asString();
}


TEST_F(AuditedJobStoreTest, GetJobByIdReturnsCorrectJob)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto job = result.value();
   auto getJobResult = store.getJobById(job.id);
   ASSERT_TRUE(getJobResult) << getJobResult.error().asString();
   auto maybeJob = getJobResult.value();

   ASSERT_TRUE(maybeJob.has_value());
   auto jobBack = maybeJob.value();
   EXPECT_EQ(jobBack.id, job.id);
   EXPECT_EQ(jobBack.status, job.status);
   EXPECT_EQ(jobBack.userId, job.userId);
   EXPECT_EQ(jobBack.launcherJobId, job.launcherJobId);
   EXPECT_EQ(jobBack.launcherData, job.launcherData);
   EXPECT_EQ(jobBack.storageUri, job.storageUri);
   EXPECT_EQ(jobBack.createdTime, job.createdTime);
}


TEST_F(AuditedJobStoreTest, GetJobByIdReturnsNullIfJobDoesNotExist)
{
   AuditedJobStore store(getTestDatabaseConnection);

   auto getJobResult = store.getJobById("d605ba5b-9909-40b5-83c2-675d407eebbd");
   ASSERT_TRUE(getJobResult) << getJobResult.error().asString();

   auto maybeJob = getJobResult.value();
   EXPECT_FALSE(maybeJob.has_value());
}


TEST_F(AuditedJobStoreTest, GetJobByIdReturnsCorrectJobWithOwnerUsername)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";
   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto job = result.value();
   auto getJobResult = store.getJobById(job.id, TEST_USER_NAME);
   ASSERT_TRUE(getJobResult) << getJobResult.error().asString();
   auto maybeJob = getJobResult.value();

   ASSERT_TRUE(maybeJob.has_value());
   auto jobBack = maybeJob.value();
   EXPECT_EQ(jobBack.id, job.id);
   EXPECT_EQ(jobBack.status, job.status);
   EXPECT_EQ(jobBack.userId, job.userId);
   EXPECT_EQ(jobBack.launcherJobId, job.launcherJobId);
   EXPECT_EQ(jobBack.launcherData, job.launcherData);
   EXPECT_EQ(jobBack.storageUri, job.storageUri);
   EXPECT_EQ(jobBack.createdTime, job.createdTime);
}


TEST_F(AuditedJobStoreTest, GetJobByIdReturnsCorrectJobWithOwnerPosixName)
{
   const int testUserId = 2;
   const std::string testUserPosixName = "test-user-2";
   Error error = addTestUser(testUserId, testUserPosixName + "@posit.co", "test-user-2");
   ASSERT_FALSE(error) << error.asString();
   
   AuditedJobStore store(getTestDatabaseConnection);

   const std::string launcherJobId = "launcher-job-1";
   const std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(),
                                 launcherJobId,
                                 testUserPosixName,
                                 storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto job = result.value();
   auto getJobResult = store.getJobById(job.id, testUserPosixName);
   ASSERT_TRUE(getJobResult) << getJobResult.error().asString();
   auto maybeJob = getJobResult.value();

   ASSERT_TRUE(maybeJob.has_value());
   auto jobBack = maybeJob.value();
   EXPECT_EQ(jobBack.id, job.id);
}


TEST_F(AuditedJobStoreTest, GetJobByIdReturnsNullIfOwnerUsernameDoesNotMatch)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";
   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto job = result.value();
   auto getJobResult = store.getJobById(job.id, "non-existent-user");
   ASSERT_TRUE(getJobResult) << getJobResult.error().asString();
   auto maybeJob = getJobResult.value();

   EXPECT_FALSE(maybeJob.has_value());
}


TEST_F(AuditedJobStoreTest, ListUsersJobsWithNoJobsReturnsEmptyList)
{
   AuditedJobStore store(getTestDatabaseConnection);

   auto jobsResult = store.listUsersJobs(1);
   ASSERT_TRUE(jobsResult) << jobsResult.error().asString();

   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 0U);
}


TEST_F(AuditedJobStoreTest, ListUsersJobsDoesNotReturnJobsForOtherUsers)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto jobsResult = store.listUsersJobs(2);
   ASSERT_TRUE(jobsResult);
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 0U);
}


TEST_F(AuditedJobStoreTest, ListUsersJobsReturnsJobsForCorrectUser)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto jobsResult = store.listUsersJobs(TEST_USER_ID);
   ASSERT_TRUE(jobsResult);
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 1U);
}


TEST_F(AuditedJobStoreTest, ListUsersJobsPaginatedWithNoJobsReturnsEmptyList)
{
   AuditedJobStore store(getTestDatabaseConnection);

   auto jobsResult = store.listUsersJobsPaginated(1, 0, 10);
   ASSERT_TRUE(jobsResult) << jobsResult.error().asString();

   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 0U);
}


TEST_F(AuditedJobStoreTest, ListUsersJobsPaginatedDoesNotReturnJobsForOtherUsers)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto jobsResult = store.listUsersJobsPaginated(2, 0, 10);
   ASSERT_TRUE(jobsResult);
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 0U);
}


TEST_F(AuditedJobStoreTest, ListUsersJobsPaginatedReturnsJobsForCorrectUser)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto jobsResult = store.listUsersJobsPaginated(TEST_USER_ID, 0, 10);
   ASSERT_TRUE(jobsResult);
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 1U);
}


TEST_F(AuditedJobStoreTest, ListUsersJobsPaginatedReturnsJobsForCorrectUserWithLimit)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId1 = "launcher-job-1";
   std::string launcherJobId2 = "launcher-job-2";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result1 = store.createJob(core::system::generateUuid(), launcherJobId1, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result1) << result1.error().asString();

   auto result2 = store.createJob(core::system::generateUuid(), launcherJobId2, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result2) << result2.error().asString();

   auto jobsResult = store.listUsersJobsPaginated(TEST_USER_ID, 0, 1);
   ASSERT_TRUE(jobsResult);
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 1U);
}


TEST_F(AuditedJobStoreTest, ListUsersJobsPaginatedReturnsJobsForCorrectUserWithOffset)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherJobId1 = "launcher-job-1";
   std::string launcherJobId2 = "launcher-job-2";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result1 = store.createJob(core::system::generateUuid(), launcherJobId1, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result1) << result1.error().asString();

   auto result2 = store.createJob(core::system::generateUuid(), launcherJobId2, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result2) << result2.error().asString();

   auto jobsResult = store.listUsersJobsPaginated(TEST_USER_ID, 1, 10);
   ASSERT_TRUE(jobsResult);
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 1U);
}


TEST_F(AuditedJobStoreTest, ListDeletableJobsReturnsCorrectJobs)
{
   AuditedJobStore store(getTestDatabaseConnection);

   // Create a job that is deletable
   std::string launcherJobId1 = "launcher-job-1";
   std::string launcherJobId2 = "launcher-job-2";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result1 = store.createJob(core::system::generateUuid(), launcherJobId1, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result1) << result1.error().asString();

   // update created in the database to be 1 day in the past
   auto job = result1.value();
   auto connection = getTestDatabaseConnection();
   std::string updateSQL = connection->driver() == Driver::Sqlite ?
      "UPDATE audited_jobs SET created = datetime('now', '-25 hours') WHERE id = :id" :
      "UPDATE audited_jobs SET created = CURRENT_TIMESTAMP - INTERVAL '25 hours' WHERE id = :id";
   
   auto result2 = store.createJob(core::system::generateUuid(), launcherJobId2, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result2) << result2.error().asString();

   Query updateQuery = connection->query(updateSQL).withInput(job.id);
   Error updateError = connection->execute(updateQuery);
   ASSERT_FALSE(updateError) << updateError.asString();

   auto jobsResult = store.listDeletableJobs(1);
   ASSERT_TRUE(jobsResult) << jobsResult.error().asString();
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 1U);
   EXPECT_EQ(jobs[0].launcherJobId, launcherJobId1);
}


TEST_F(AuditedJobStoreTest, ListDeletableJobsReturnsCorrectJobsWithZeroDaysOld)
{
   AuditedJobStore store(getTestDatabaseConnection);

   // Create a job that is deletable
   std::string launcherJobId1 = "launcher-job-1";
   std::string launcherJobId2 = "launcher-job-2";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result1 = store.createJob(core::system::generateUuid(), launcherJobId1, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result1) << result1.error().asString();

   // update created in the database to be 1 minute in the past
   auto job = result1.value();
   auto connection = getTestDatabaseConnection();
   std::string updateSQL = connection->driver() == Driver::Sqlite ?
      "UPDATE audited_jobs SET created = datetime('now', '-1 minute') WHERE id = :id" :
      "UPDATE audited_jobs SET created = CURRENT_TIMESTAMP - INTERVAL '1 minute' WHERE id = :id";
   
   auto result2 = store.createJob(core::system::generateUuid(), launcherJobId2, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result2) << result2.error().asString();

   Query updateQuery = connection->query(updateSQL).withInput(job.id);
   Error updateError = connection->execute(updateQuery);
   ASSERT_FALSE(updateError) << updateError.asString();

   auto jobsResult = store.listDeletableJobs(0);
   ASSERT_TRUE(jobsResult) << jobsResult.error().asString();
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 2U);
   EXPECT_EQ(jobs[0].launcherJobId, launcherJobId1);
   EXPECT_EQ(jobs[1].launcherJobId, launcherJobId2);
}


TEST_F(AuditedJobStoreTest, ListDeletableJobsReturnsNoJobsCorrectly)
{
   AuditedJobStore store(getTestDatabaseConnection);

   auto jobsResult = store.listDeletableJobs(0);
   ASSERT_TRUE(jobsResult) << jobsResult.error().asString();
   auto jobs = jobsResult.value();
   EXPECT_EQ(jobs.size(), 0U);
}


TEST_F(AuditedJobStoreTest, ProcessJobSuccessfulJobWorks)
{
   AuditedJobStore store(getTestDatabaseConnection);
   
   std::string launcherJobId = "launcher-job-1";

   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto job = result.value();
   std::string launcherData = "{\"key\": \"value\"}";
   auto updateResult = store.processJob(job.id, launcherData);
   ASSERT_TRUE(updateResult) << updateResult.error().asString();

   auto updatedJob = updateResult.value();
   EXPECT_EQ(updatedJob.status, AuditedJobStatus::PROCESSING);
   ASSERT_TRUE(updatedJob.launcherData.has_value());
   EXPECT_EQ(updatedJob.launcherData.value(), "{\"key\": \"value\"}");
   ASSERT_TRUE(updatedJob.storageUri.has_value());
   EXPECT_EQ(updatedJob.storageUri.value(), "file:///tmp/audited-job-store-test");
}


TEST_F(AuditedJobStoreTest, ProcessJobWithInvalidJobIdFails)
{
   AuditedJobStore store(getTestDatabaseConnection);

   std::string launcherData = "{\"key\": \"value\"}";
   auto updateResult = store.processJob("invalid-id", launcherData);
   EXPECT_FALSE(updateResult);
}


TEST_F(AuditedJobStoreTest, CompleteJobUpdatesJobStatusToCompleted)
{
   AuditedJobStore store(getTestDatabaseConnection);

   // Create a job
   std::string launcherJobId = "launcher-job-1";
   std::string storageUri = "file:///tmp/audited-job-store-test";
   auto result = store.createJob(core::system::generateUuid(), launcherJobId, TEST_USER_NAME, storageUri);
   ASSERT_TRUE(result) << result.error().asString();

   auto job = result.value();

   auto completeResult = store.completeJob(job.id);
   ASSERT_TRUE(completeResult) << completeResult.error().asString();

   // Verify the job status is updated to COMPLETED
   auto updatedJobResult = store.getJobById(job.id);
   ASSERT_TRUE(updatedJobResult) << updatedJobResult.error().asString();

   auto maybeUpdatedJob = updatedJobResult.value();
   ASSERT_TRUE(maybeUpdatedJob.has_value());
   auto updatedJob = maybeUpdatedJob.value();

   EXPECT_EQ(updatedJob.status, AuditedJobStatus::COMPLETED);
   ASSERT_TRUE(updatedJob.storageUri.has_value());
   EXPECT_EQ(updatedJob.storageUri.value(), "file:///tmp/audited-job-store-test");
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
