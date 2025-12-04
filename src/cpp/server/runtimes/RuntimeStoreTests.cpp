/*
 * RuntimeStoreTests.cpp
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
#include <core/Database.hpp>
#include <boost/filesystem.hpp>
#include <boost/thread/thread.hpp>
#include <gtest/gtest.h>

#include "Runtime.hpp"
#include "RuntimeStore.hpp"
#include "../ServerDatabaseTests.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace runtimes {

int TEST_USER_ID = 1;
std::string TEST_USER_NAME = "test-user";

boost::shared_ptr<IConnection> getTestDatabaseConnection()
{
   // By default these tests run using sqlite but if the RSTUDIO_TEST_DATABASE_PROVIDER is set to postgresql
   // then we use that instead. The initializePostgresqlDatabase call also looks for a number of environment
   // variables to be set. If using dev containers locally a postgres database can be setup in your config.toml
   // and the environment variables can be passed in on the command line when running the tests.
   const char* dbProvider = std::getenv("RSTUDIO_TEST_DATABASE_PROVIDER");
   if (dbProvider != nullptr && std::string(dbProvider) == std::string("postgresql")) {
      auto connectionResult = rstudio::server::test::initializePostgresqlDatabase();
      static boost::shared_ptr<IConnection> connection = connectionResult ? connectionResult.value() : nullptr;
      return connection;
   } else {
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      static FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string()).completeChildPath("runtime-store-test.sqlite");
      auto connectionResult = rstudio::server::test::initializeSQLiteDatabase(dbPath);
      static boost::shared_ptr<IConnection> connection = connectionResult ? connectionResult.value() : nullptr;
      return connection;
   }
}

void setupDb()
{
   auto connection = getTestDatabaseConnection();
   connection->executeStr("DELETE FROM cluster_runtimes");
}

TEST(RuntimeStoreTests, createRuntimes_creates_runtime_successfully)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create a runtime specification
   RuntimeCreate runtimeCreate;
   runtimeCreate.clusterName = "test-cluster";
   runtimeCreate.resourceId = "test-resource";
   runtimeCreate.language = RuntimeLanguage::R;
   runtimeCreate.displayName = "Test Runtime";
   runtimeCreate.source = "user";
   runtimeCreate.path = "/path/to/runtime";
   runtimeCreate.executable = "/path/to/r";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate);

   // Create the runtime
   auto result = store->createRuntimes(runtimeCreates);
   ASSERT_TRUE(result);

   auto runtimes = result.value();
   ASSERT_EQ(runtimes.size(), 1);

   auto runtime = runtimes[0];
   ASSERT_FALSE(runtime.runtimeId.empty());
   ASSERT_EQ(runtime.clusterName, runtimeCreate.clusterName);
   ASSERT_EQ(runtime.resourceId, runtimeCreate.resourceId);
   ASSERT_EQ(runtime.language, runtimeCreate.language);
   ASSERT_EQ(runtime.displayName, runtimeCreate.displayName);
   ASSERT_EQ(runtime.source, runtimeCreate.source);
   ASSERT_EQ(runtime.path, runtimeCreate.path);
   ASSERT_EQ(runtime.executable, runtimeCreate.executable);
}

TEST(RuntimeStoreTests, createRuntimes_creates_runtime_with_null_resourceId_successfully)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create a runtime specification with a null resourceId
   RuntimeCreate runtimeCreate;
   runtimeCreate.clusterName = "test-cluster";
   runtimeCreate.resourceId = boost::none;  // Set resourceId to null
   runtimeCreate.language = RuntimeLanguage::R;
   runtimeCreate.displayName = "Test Runtime with Null ResourceId";
   runtimeCreate.source = "user";
   runtimeCreate.path = "/path/to/runtime/null-resource";
   runtimeCreate.executable = "/path/to/r";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate);

   // Create the runtime
   auto result = store->createRuntimes(runtimeCreates);
   ASSERT_TRUE(result);

   auto runtimes = result.value();
   ASSERT_EQ(runtimes.size(), 1);

   auto runtime = runtimes[0];
   ASSERT_FALSE(runtime.runtimeId.empty());
   ASSERT_EQ(runtime.clusterName, runtimeCreate.clusterName);
   ASSERT_EQ(runtime.resourceId, boost::none);  // Check that resourceId is null
   ASSERT_EQ(runtime.language, runtimeCreate.language);
   ASSERT_EQ(runtime.displayName, runtimeCreate.displayName);
   ASSERT_EQ(runtime.source, runtimeCreate.source);
   ASSERT_EQ(runtime.path, runtimeCreate.path);
   ASSERT_EQ(runtime.executable, runtimeCreate.executable);
}

TEST(RuntimeStoreTests, createRuntimes_updates_existing_runtime)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create initial runtime
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster";
   runtimeCreate1.resourceId = "test-resource";
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "Test Runtime";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/runtime";
   runtimeCreate1.executable = "/path/to/r";

   std::vector<RuntimeCreate> runtimeCreates1;
   runtimeCreates1.push_back(runtimeCreate1);

   auto result1 = store->createRuntimes(runtimeCreates1);
   ASSERT_TRUE(result1);

   auto runtimes1 = result1.value();
   ASSERT_EQ(runtimes1.size(), 1);
   auto runtime1 = runtimes1[0];

   // Update the runtime with new info but same cluster and path
   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster";
   runtimeCreate2.resourceId = "test-resource";
   runtimeCreate2.language = RuntimeLanguage::Python;  // Changed
   runtimeCreate2.displayName = "Updated Runtime";     // Changed
   runtimeCreate2.source = "system";                   // Changed
   runtimeCreate2.path = "/path/to/runtime";           // Same (part of unique key)
   runtimeCreate2.executable = "/path/to/python";      // Changed

   std::vector<RuntimeCreate> runtimeCreates2;
   runtimeCreates2.push_back(runtimeCreate2);

   auto result2 = store->createRuntimes(runtimeCreates2);
   ASSERT_TRUE(result2);

   auto runtimes2 = result2.value();
   ASSERT_EQ(runtimes2.size(), 1);

   auto runtime2 = runtimes2[0];
   ASSERT_EQ(runtime2.runtimeId, runtime1.runtimeId);  // Same runtime ID
   ASSERT_EQ(runtime2.language, RuntimeLanguage::Python);
   ASSERT_EQ(runtime2.displayName, "Updated Runtime");
   ASSERT_EQ(runtime2.source, "system");
   ASSERT_EQ(runtime2.executable, "/path/to/python");
}

TEST(RuntimeStoreTests, createRuntimes_updates_existing_runtime_with_null_resourceId)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create initial runtime with null resourceId
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster-null";
   runtimeCreate1.resourceId = boost::none;  // Null resourceId
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "Test Runtime Null";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/runtime-null";
   runtimeCreate1.executable = "/path/to/r";

   std::vector<RuntimeCreate> runtimeCreates1;
   runtimeCreates1.push_back(runtimeCreate1);

   auto result1 = store->createRuntimes(runtimeCreates1);
   ASSERT_TRUE(result1);

   auto runtimes1 = result1.value();
   ASSERT_EQ(runtimes1.size(), 1);
   auto runtime1 = runtimes1[0];
   ASSERT_EQ(runtime1.resourceId, boost::none);  // Verify resourceId is null

   // Update the runtime with new info but same cluster and path, keeping resourceId as null
   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster-null";
   runtimeCreate2.resourceId = boost::none;  // Still null
   runtimeCreate2.language = RuntimeLanguage::Python;  // Changed
   runtimeCreate2.displayName = "Updated Runtime Null"; // Changed
   runtimeCreate2.source = "system";                   // Changed
   runtimeCreate2.path = "/path/to/runtime-null";      // Same (part of unique key)
   runtimeCreate2.executable = "/path/to/python";      // Changed

   std::vector<RuntimeCreate> runtimeCreates2;
   runtimeCreates2.push_back(runtimeCreate2);

   auto result2 = store->createRuntimes(runtimeCreates2);
   ASSERT_TRUE(result2);

   auto runtimes2 = result2.value();
   ASSERT_EQ(runtimes2.size(), 1);

   auto runtime2 = runtimes2[0];
   ASSERT_EQ(runtime2.runtimeId, runtime1.runtimeId);  // Same runtime ID
   ASSERT_EQ(runtime2.resourceId, boost::none);        // Still null
   ASSERT_EQ(runtime2.language, RuntimeLanguage::Python);
   ASSERT_EQ(runtime2.displayName, "Updated Runtime Null");
   ASSERT_EQ(runtime2.source, "system");
   ASSERT_EQ(runtime2.executable, "/path/to/python");
}

TEST(RuntimeStoreTests, createRuntimes_handles_multiple_runtimes)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create multiple runtimes
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster";
   runtimeCreate1.resourceId = "test-resource";
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "R Runtime";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/r/runtime";
   runtimeCreate1.executable = "/path/to/r";

   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster";
   runtimeCreate2.resourceId = "test-resource";
   runtimeCreate2.language = RuntimeLanguage::Python;
   runtimeCreate2.displayName = "Python Runtime";
   runtimeCreate2.source = "user";
   runtimeCreate2.path = "/path/to/python/runtime";
   runtimeCreate2.executable = "/path/to/python";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate1);
   runtimeCreates.push_back(runtimeCreate2);

   core::Result<std::vector<Runtime>> result = store->createRuntimes(runtimeCreates);

   // Print error information to help with debugging
   if (!result) {
      fprintf(stderr, "Error creating runtimes: %s\n", result.error().asString().c_str());
      fprintf(stderr, "Error code: %d\n", result.error().getCode());
   }

   // Check result and provide error context
   if (!result) {
      ADD_FAILURE() << "Error creating runtimes: " << result.error().asString();
   }
   ASSERT_TRUE(result);

   auto runtimes = result.value();
   ASSERT_EQ(runtimes.size(), 2);

   // Verify first runtime
   bool foundR = false;
   bool foundPython = false;

   for (const Runtime& runtime : runtimes)
   {
      if (runtime.language == RuntimeLanguage::R)
      {
         foundR = true;
         ASSERT_EQ(runtime.displayName, "R Runtime");
         ASSERT_EQ(runtime.path, "/path/to/r/runtime");
      }
      else if (runtime.language == RuntimeLanguage::Python)
      {
         foundPython = true;
         ASSERT_EQ(runtime.displayName, "Python Runtime");
         ASSERT_EQ(runtime.path, "/path/to/python/runtime");
      }
   }

   ASSERT_TRUE(foundR);
   ASSERT_TRUE(foundPython);
}

TEST(RuntimeStoreTests, listRuntimes_returns_all_runtimes)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create multiple runtimes - both with resourceId and with null resourceId
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster1";
   runtimeCreate1.resourceId = "test-resource1";  // With resourceId
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "R Runtime";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/r/runtime";
   runtimeCreate1.executable = "/path/to/r";

   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster2";
   runtimeCreate2.resourceId = "test-resource2";  // With resourceId
   runtimeCreate2.language = RuntimeLanguage::Python;
   runtimeCreate2.displayName = "Python Runtime";
   runtimeCreate2.source = "user";
   runtimeCreate2.path = "/path/to/python/runtime";
   runtimeCreate2.executable = "/path/to/python";

   RuntimeCreate runtimeCreate3;
   runtimeCreate3.clusterName = "test-cluster3";
   runtimeCreate3.resourceId = boost::none;  // With null resourceId
   runtimeCreate3.language = RuntimeLanguage::R;
   runtimeCreate3.displayName = "R Runtime Null ResourceId";
   runtimeCreate3.source = "user";
   runtimeCreate3.path = "/path/to/r/runtime-null";
   runtimeCreate3.executable = "/path/to/r";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate1);
   runtimeCreates.push_back(runtimeCreate2);
   runtimeCreates.push_back(runtimeCreate3);

   // Create the runtimes
   auto createResult = store->createRuntimes(runtimeCreates);
   ASSERT_TRUE(createResult);

   // List all runtimes
   auto listResult = store->listRuntimes();
   ASSERT_TRUE(listResult);

   auto listedRuntimes = listResult.value();
   ASSERT_EQ(listedRuntimes.size(), 3);  // Should have all three runtimes

   // Verify all runtimes are included
   bool foundR = false;
   bool foundPython = false;
   bool foundRNull = false;

   for (const Runtime& runtime : listedRuntimes)
   {
      if (runtime.clusterName == "test-cluster1")
      {
         foundR = true;
         ASSERT_TRUE(runtime.resourceId.has_value());  // Should have resourceId
         ASSERT_EQ(runtime.resourceId.get(), "test-resource1");
         ASSERT_EQ(runtime.language, RuntimeLanguage::R);
         ASSERT_EQ(runtime.displayName, "R Runtime");
      }
      else if (runtime.clusterName == "test-cluster2")
      {
         foundPython = true;
         ASSERT_TRUE(runtime.resourceId.has_value());  // Should have resourceId
         ASSERT_EQ(runtime.resourceId.get(), "test-resource2");
         ASSERT_EQ(runtime.language, RuntimeLanguage::Python);
         ASSERT_EQ(runtime.displayName, "Python Runtime");
      }
      else if (runtime.clusterName == "test-cluster3")
      {
         foundRNull = true;
         ASSERT_FALSE(runtime.resourceId.has_value());  // Should NOT have resourceId
         ASSERT_EQ(runtime.language, RuntimeLanguage::R);
         ASSERT_EQ(runtime.displayName, "R Runtime Null ResourceId");
      }
   }

   ASSERT_TRUE(foundR);
   ASSERT_TRUE(foundPython);
   ASSERT_TRUE(foundRNull);
}

TEST(RuntimeStoreTests, listRuntimes_with_cluster_parameters_returns_filtered_runtimes)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create multiple runtimes for different clusters
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster1";
   runtimeCreate1.resourceId = "test-resource1";
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "R Runtime";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/r/runtime";
   runtimeCreate1.executable = "/path/to/r";

   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster2";
   runtimeCreate2.resourceId = "test-resource2";
   runtimeCreate2.language = RuntimeLanguage::Python;
   runtimeCreate2.displayName = "Python Runtime";
   runtimeCreate2.source = "user";
   runtimeCreate2.path = "/path/to/python/runtime";
   runtimeCreate2.executable = "/path/to/python";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate1);
   runtimeCreates.push_back(runtimeCreate2);

   // Create the runtimes
   auto createResult = store->createRuntimes(runtimeCreates);
   ASSERT_TRUE(createResult);

   // List runtimes for specific cluster
   auto listResult = store->listRuntimes(
      "test-cluster1",
      boost::optional<std::string>{"test-resource1"});
   ASSERT_TRUE(listResult);

   auto listedRuntimes = listResult.value();
   ASSERT_EQ(listedRuntimes.size(), 1);
   ASSERT_EQ(listedRuntimes[0].clusterName, "test-cluster1");
   ASSERT_EQ(listedRuntimes[0].language, RuntimeLanguage::R);
}

TEST(RuntimeStoreTests, listRuntimes_with_null_resourceId_returns_filtered_runtimes)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create runtimes - one with resourceId and one with null resourceId
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster-filter";
   runtimeCreate1.resourceId = "test-resource-filter";
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "R Runtime with ResourceId";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/r/runtime-with-resource";
   runtimeCreate1.executable = "/path/to/r";

   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster-filter";
   runtimeCreate2.resourceId = boost::none;  // Null resourceId
   runtimeCreate2.language = RuntimeLanguage::Python;
   runtimeCreate2.displayName = "Python Runtime with Null ResourceId";
   runtimeCreate2.source = "user";
   runtimeCreate2.path = "/path/to/python/runtime-null-resource";
   runtimeCreate2.executable = "/path/to/python";

   RuntimeCreate runtimeCreate3;
   runtimeCreate3.clusterName = "different-cluster";
   runtimeCreate3.resourceId = boost::none;  // Null resourceId in different cluster
   runtimeCreate3.language = RuntimeLanguage::R;
   runtimeCreate3.displayName = "R Runtime with Null ResourceId Different Cluster";
   runtimeCreate3.source = "user";
   runtimeCreate3.path = "/path/to/r/runtime-different-cluster";
   runtimeCreate3.executable = "/path/to/r";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate1);
   runtimeCreates.push_back(runtimeCreate2);
   runtimeCreates.push_back(runtimeCreate3);

   // Create the runtimes
   auto createResult = store->createRuntimes(runtimeCreates);
   ASSERT_TRUE(createResult);

   // List runtimes for specific cluster with null resourceId
   auto listResult = store->listRuntimes(
      "test-cluster-filter",
      boost::none);  // Pass null resourceId filter
   ASSERT_TRUE(listResult);

   auto listedRuntimes = listResult.value();

   // Should find only the runtime with null resourceId in the specified cluster
   ASSERT_EQ(listedRuntimes.size(), 2);
   ASSERT_EQ(listedRuntimes[0].clusterName, "test-cluster-filter");
   ASSERT_EQ(listedRuntimes[0].resourceId, boost::none);  // Should be null
   ASSERT_EQ(listedRuntimes[0].language, RuntimeLanguage::Python);
   ASSERT_EQ(listedRuntimes[0].displayName, "Python Runtime with Null ResourceId");
}

TEST(RuntimeStoreTests, deleteRuntime_removes_a_runtime)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create a runtime
   RuntimeCreate runtimeCreate;
   runtimeCreate.clusterName = "test-cluster";
   runtimeCreate.resourceId = "test-resource";
   runtimeCreate.language = RuntimeLanguage::R;
   runtimeCreate.displayName = "Test Runtime";
   runtimeCreate.source = "user";
   runtimeCreate.path = "/path/to/runtime";
   runtimeCreate.executable = "/path/to/r";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate);

   auto createResult = store->createRuntimes(runtimeCreates);
   ASSERT_TRUE(createResult);

   auto runtimes = createResult.value();
   ASSERT_EQ(runtimes.size(), 1);

   // Use runtimeId string directly without conversion to int
   // The test was trying to convert a UUID to int which causes std::stoi to fail
   std::string runtimeIdStr = runtimes[0].runtimeId;

   // Print the runtime_id for debugging
   fprintf(stderr, "Runtime ID for deletion: %s\n", runtimeIdStr.c_str());

   // Delete the runtime
   Error deleteError = store->deleteRuntime(runtimeIdStr);
   ASSERT_FALSE(deleteError);

   // Verify it's gone
   auto listResult = store->listRuntimes();
   ASSERT_TRUE(listResult);

   auto listedRuntimes = listResult.value();
   ASSERT_TRUE(listedRuntimes.empty());
}

TEST(RuntimeStoreTests, deleteRuntimes_removes_all_runtimes_for_a_cluster)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create multiple runtimes for the same cluster
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster";
   runtimeCreate1.resourceId = "test-resource";
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "R Runtime";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/r/runtime";
   runtimeCreate1.executable = "/path/to/r";

   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster";
   runtimeCreate2.resourceId = "test-resource";
   runtimeCreate2.language = RuntimeLanguage::Python;
   runtimeCreate2.displayName = "Python Runtime";
   runtimeCreate2.source = "user";
   runtimeCreate2.path = "/path/to/python/runtime";
   runtimeCreate2.executable = "/path/to/python";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate1);
   runtimeCreates.push_back(runtimeCreate2);

   // Create the runtimes
   auto createResult = store->createRuntimes(runtimeCreates);

   // Print error information to help with debugging
   if (!createResult) {
      fprintf(stderr, "Error creating runtimes for cluster deletion test: %s\n",
              createResult.error().asString().c_str());
      fprintf(stderr, "Error code: %d\n", createResult.error().getCode());
   }

   ASSERT_TRUE(createResult);

   // Delete all runtimes for the cluster
   Error deleteError = store->deleteRuntimes(
      "test-cluster",
      boost::optional<std::string>{"test-resource"});
   ASSERT_FALSE(deleteError);

   // Verify they're gone
   auto listResult = store->listRuntimes();
   ASSERT_TRUE(listResult);

   auto listedRuntimes = listResult.value();
   ASSERT_TRUE(listedRuntimes.empty());
}

TEST(RuntimeStoreTests, deleteRuntime_fails_with_invalid_ID)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Attempt to delete non-existent runtime (use valid UUID format for PostgreSQL compatibility)
   Error deleteError = store->deleteRuntime("00000000-0000-0000-0000-000000000000");
   ASSERT_TRUE(deleteError);
   ASSERT_EQ(deleteError.getProperty("code"), "no_such_file_or_directory");
}

TEST(RuntimeStoreTests, deleteRuntimes_fails_with_invalid_cluster_info)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Attempt to delete runtimes for non-existent cluster
   Error deleteError = store->deleteRuntimes(
      "non-existent-name",
      boost::none);
   ASSERT_TRUE(deleteError);
   ASSERT_EQ(deleteError.getProperty("code"), "no_such_file_or_directory");
}

TEST(RuntimeStoreTests, deleteRuntimes_removes_runtimes_with_null_resourceId)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create multiple runtimes for the same cluster, one with null resourceId
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster-null-delete";
   runtimeCreate1.resourceId = "test-resource-delete";
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "R Runtime";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/r/runtime-delete";
   runtimeCreate1.executable = "/path/to/r";

   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster-null-delete";
   runtimeCreate2.resourceId = boost::none;  // Null resourceId
   runtimeCreate2.language = RuntimeLanguage::Python;
   runtimeCreate2.displayName = "Python Runtime with Null ResourceId";
   runtimeCreate2.source = "user";
   runtimeCreate2.path = "/path/to/python/runtime-null-delete";
   runtimeCreate2.executable = "/path/to/python";

   std::vector<RuntimeCreate> runtimeCreates;
   runtimeCreates.push_back(runtimeCreate1);
   runtimeCreates.push_back(runtimeCreate2);

   // Create the runtimes
   auto createResult = store->createRuntimes(runtimeCreates);

   // Print error information to help with debugging
   if (!createResult) {
      fprintf(stderr, "Error creating runtimes for null resourceId deletion test: %s\n",
              createResult.error().asString().c_str());
      fprintf(stderr, "Error code: %d\n", createResult.error().getCode());
   }

   ASSERT_TRUE(createResult);

   // First, verify both runtimes exist
   auto listResult1 = store->listRuntimes("test-cluster-null-delete", boost::none);
   ASSERT_TRUE(listResult1);
   ASSERT_EQ(listResult1.value().size(), 2);
   ASSERT_EQ(listResult1.value()[0].resourceId, boost::none);

   auto listResult2 = store->listRuntimes("test-cluster-null-delete", boost::optional<std::string>{"test-resource-delete"});
   ASSERT_TRUE(listResult2);
   ASSERT_EQ(listResult2.value().size(), 1);  // One runtime with resourceId
   ASSERT_EQ(listResult2.value()[0].resourceId, boost::optional<std::string>{"test-resource-delete"});

   // Delete only the runtime with null resourceId
   Error deleteError = store->deleteRuntimes(
      "test-cluster-null-delete",
      boost::none);
   ASSERT_FALSE(deleteError);

   auto listResult3 = store->listRuntimes("test-cluster-null-delete", boost::none);
   ASSERT_TRUE(listResult3);
   ASSERT_TRUE(listResult3.value().empty());
}

TEST(RuntimeStoreTests, createRuntimes_sets_updated_time_when_updating_existing_runtime)
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Create initial runtime
   RuntimeCreate runtimeCreate1;
   runtimeCreate1.clusterName = "test-cluster-timestamp";
   runtimeCreate1.resourceId = "test-resource-timestamp";
   runtimeCreate1.language = RuntimeLanguage::R;
   runtimeCreate1.displayName = "Test Runtime";
   runtimeCreate1.source = "user";
   runtimeCreate1.path = "/path/to/runtime/timestamp";
   runtimeCreate1.executable = "/path/to/r";

   std::vector<RuntimeCreate> runtimeCreates1;
   runtimeCreates1.push_back(runtimeCreate1);

   auto result1 = store->createRuntimes(runtimeCreates1);
   ASSERT_TRUE(result1);

   auto runtimes1 = result1.value();
   ASSERT_EQ(runtimes1.size(), 1);
   auto runtime1 = runtimes1[0];

   // Verify created_time and updated_time are set
   ASSERT_FALSE(runtime1.createdTime.is_not_a_date_time());
   ASSERT_TRUE(!runtime1.updatedTime.is_not_a_date_time());

   // Store the original timestamps
   boost::posix_time::ptime originalCreatedTime = runtime1.createdTime;
   boost::posix_time::ptime originalUpdatedTime = runtime1.updatedTime;

   // Sleep briefly to ensure timestamps will differ
   boost::this_thread::sleep_for(boost::chrono::milliseconds(100));

   // Update the runtime with new info but same cluster and path
   RuntimeCreate runtimeCreate2;
   runtimeCreate2.clusterName = "test-cluster-timestamp";
   runtimeCreate2.resourceId = "test-resource-timestamp";
   runtimeCreate2.language = RuntimeLanguage::Python;  // Changed
   runtimeCreate2.displayName = "Updated Runtime";     // Changed
   runtimeCreate2.source = "system";                   // Changed
   runtimeCreate2.path = "/path/to/runtime/timestamp"; // Same (part of unique key)
   runtimeCreate2.executable = "/path/to/python";      // Changed

   std::vector<RuntimeCreate> runtimeCreates2;
   runtimeCreates2.push_back(runtimeCreate2);

   auto result2 = store->createRuntimes(runtimeCreates2);
   ASSERT_TRUE(result2);

   auto runtimes2 = result2.value();
   ASSERT_EQ(runtimes2.size(), 1);

   auto runtime2 = runtimes2[0];

   // Verify the runtime was updated, not replaced
   ASSERT_EQ(runtime2.runtimeId, runtime1.runtimeId);

   // Verify created_time stayed the same
   ASSERT_EQ(runtime2.createdTime, originalCreatedTime);

   // Verify updated_time was set and is different from the original
   ASSERT_TRUE(!runtime2.updatedTime.is_not_a_date_time());
   ASSERT_TRUE(runtime2.updatedTime > originalUpdatedTime);
}

} // namespace runtimes
} // namespace server
} // namespace rstudio