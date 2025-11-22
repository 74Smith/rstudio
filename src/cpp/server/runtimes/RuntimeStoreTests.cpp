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
#include <tests/vendor/catch.hpp>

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
      static boost::shared_ptr<IConnection> connection = rstudio::server::test::initializePostgresqlDatabase();
      return connection;
   } else {
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      static FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string()).completeChildPath("runtime-store-test.sqlite");
      static boost::shared_ptr<IConnection> connection = rstudio::server::test::initializeSQLiteDatabase(dbPath);
      return connection;
   }
}

void setupDb()
{
   auto connection = getTestDatabaseConnection();
   connection->executeStr("DELETE FROM cluster_runtimes");
}

TEST_CASE("RuntimeStore tests - createRuntimes creates runtime successfully")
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
   REQUIRE(result);

   auto runtimes = result.value();
   REQUIRE(runtimes.size() == 1);

   auto runtime = runtimes[0];
   REQUIRE(!runtime.runtimeId.empty());
   REQUIRE(runtime.clusterName == runtimeCreate.clusterName);
   REQUIRE(runtime.resourceId == runtimeCreate.resourceId);
   REQUIRE(runtime.language == runtimeCreate.language);
   REQUIRE(runtime.displayName == runtimeCreate.displayName);
   REQUIRE(runtime.source == runtimeCreate.source);
   REQUIRE(runtime.path == runtimeCreate.path);
   REQUIRE(runtime.executable == runtimeCreate.executable);
}

TEST_CASE("RuntimeStore tests - createRuntimes creates runtime with null resourceId successfully")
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
   REQUIRE(result);

   auto runtimes = result.value();
   REQUIRE(runtimes.size() == 1);

   auto runtime = runtimes[0];
   REQUIRE(!runtime.runtimeId.empty());
   REQUIRE(runtime.clusterName == runtimeCreate.clusterName);
   REQUIRE(runtime.resourceId == boost::none);  // Check that resourceId is null
   REQUIRE(runtime.language == runtimeCreate.language);
   REQUIRE(runtime.displayName == runtimeCreate.displayName);
   REQUIRE(runtime.source == runtimeCreate.source);
   REQUIRE(runtime.path == runtimeCreate.path);
   REQUIRE(runtime.executable == runtimeCreate.executable);
}

TEST_CASE("RuntimeStore tests - createRuntimes updates existing runtime")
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
   REQUIRE(result1);

   auto runtimes1 = result1.value();
   REQUIRE(runtimes1.size() == 1);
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
   REQUIRE(result2);

   auto runtimes2 = result2.value();
   REQUIRE(runtimes2.size() == 1);

   auto runtime2 = runtimes2[0];
   REQUIRE(runtime2.runtimeId == runtime1.runtimeId);  // Same runtime ID
   REQUIRE(runtime2.language == RuntimeLanguage::Python);
   REQUIRE(runtime2.displayName == "Updated Runtime");
   REQUIRE(runtime2.source == "system");
   REQUIRE(runtime2.executable == "/path/to/python");
}

TEST_CASE("RuntimeStore tests - createRuntimes updates existing runtime with null resourceId")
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
   REQUIRE(result1);

   auto runtimes1 = result1.value();
   REQUIRE(runtimes1.size() == 1);
   auto runtime1 = runtimes1[0];
   REQUIRE(runtime1.resourceId == boost::none);  // Verify resourceId is null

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
   REQUIRE(result2);

   auto runtimes2 = result2.value();
   REQUIRE(runtimes2.size() == 1);

   auto runtime2 = runtimes2[0];
   REQUIRE(runtime2.runtimeId == runtime1.runtimeId);  // Same runtime ID
   REQUIRE(runtime2.resourceId == boost::none);        // Still null
   REQUIRE(runtime2.language == RuntimeLanguage::Python);
   REQUIRE(runtime2.displayName == "Updated Runtime Null");
   REQUIRE(runtime2.source == "system");
   REQUIRE(runtime2.executable == "/path/to/python");
}

TEST_CASE("RuntimeStore tests - createRuntimes handles multiple runtimes")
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

   // Use simpler CAPTURE syntax
   if (!result) {
      std::string errorMsg = "Error creating runtimes: " + result.error().asString();
      CAPTURE(errorMsg);
   }
   REQUIRE(result);

   auto runtimes = result.value();
   REQUIRE(runtimes.size() == 2);

   // Verify first runtime
   bool foundR = false;
   bool foundPython = false;

   for (const Runtime& runtime : runtimes)
   {
      if (runtime.language == RuntimeLanguage::R)
      {
         foundR = true;
         REQUIRE(runtime.displayName == "R Runtime");
         REQUIRE(runtime.path == "/path/to/r/runtime");
      }
      else if (runtime.language == RuntimeLanguage::Python)
      {
         foundPython = true;
         REQUIRE(runtime.displayName == "Python Runtime");
         REQUIRE(runtime.path == "/path/to/python/runtime");
      }
   }

   REQUIRE(foundR);
   REQUIRE(foundPython);
}

TEST_CASE("RuntimeStore tests - listRuntimes returns all runtimes")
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
   REQUIRE(createResult);

   // List all runtimes
   auto listResult = store->listRuntimes();
   REQUIRE(listResult);

   auto listedRuntimes = listResult.value();
   REQUIRE(listedRuntimes.size() == 3);  // Should have all three runtimes

   // Verify all runtimes are included
   bool foundR = false;
   bool foundPython = false;
   bool foundRNull = false;

   for (const Runtime& runtime : listedRuntimes)
   {
      if (runtime.clusterName == "test-cluster1")
      {
         foundR = true;
         REQUIRE(runtime.resourceId);  // Should have resourceId
         REQUIRE(runtime.resourceId.get() == "test-resource1");
         REQUIRE(runtime.language == RuntimeLanguage::R);
         REQUIRE(runtime.displayName == "R Runtime");
      }
      else if (runtime.clusterName == "test-cluster2")
      {
         foundPython = true;
         REQUIRE(runtime.resourceId);  // Should have resourceId
         REQUIRE(runtime.resourceId.get() == "test-resource2");
         REQUIRE(runtime.language == RuntimeLanguage::Python);
         REQUIRE(runtime.displayName == "Python Runtime");
      }
      else if (runtime.clusterName == "test-cluster3")
      {
         foundRNull = true;
         REQUIRE(!runtime.resourceId);  // Should NOT have resourceId
         REQUIRE(runtime.language == RuntimeLanguage::R);
         REQUIRE(runtime.displayName == "R Runtime Null ResourceId");
      }
   }

   REQUIRE(foundR);
   REQUIRE(foundPython);
   REQUIRE(foundRNull);
}

TEST_CASE("RuntimeStore tests - listRuntimes with cluster parameters returns filtered runtimes")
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
   REQUIRE(createResult);

   // List runtimes for specific cluster
   auto listResult = store->listRuntimes(
      "test-cluster1",
      boost::optional<std::string>{"test-resource1"});
   REQUIRE(listResult);

   auto listedRuntimes = listResult.value();
   REQUIRE(listedRuntimes.size() == 1);
   REQUIRE(listedRuntimes[0].clusterName == "test-cluster1");
   REQUIRE(listedRuntimes[0].language == RuntimeLanguage::R);
}

TEST_CASE("RuntimeStore tests - listRuntimes with null resourceId returns filtered runtimes")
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
   REQUIRE(createResult);

   // List runtimes for specific cluster with null resourceId
   auto listResult = store->listRuntimes(
      "test-cluster-filter",
      boost::none);  // Pass null resourceId filter
   REQUIRE(listResult);

   auto listedRuntimes = listResult.value();

   // Should find only the runtime with null resourceId in the specified cluster
   REQUIRE(listedRuntimes.size() == 2);
   REQUIRE(listedRuntimes[0].clusterName == "test-cluster-filter");
   REQUIRE(listedRuntimes[0].resourceId == boost::none);  // Should be null
   REQUIRE(listedRuntimes[0].language == RuntimeLanguage::Python);
   REQUIRE(listedRuntimes[0].displayName == "Python Runtime with Null ResourceId");
}

TEST_CASE("RuntimeStore tests - deleteRuntime removes a runtime")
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
   REQUIRE(createResult);

   auto runtimes = createResult.value();
   REQUIRE(runtimes.size() == 1);

   // Use runtimeId string directly without conversion to int
   // The test was trying to convert a UUID to int which causes std::stoi to fail
   std::string runtimeIdStr = runtimes[0].runtimeId;

   // Print the runtime_id for debugging
   fprintf(stderr, "Runtime ID for deletion: %s\n", runtimeIdStr.c_str());

   // Delete the runtime
   Error deleteError = store->deleteRuntime(runtimeIdStr);
   REQUIRE_FALSE(deleteError);

   // Verify it's gone
   auto listResult = store->listRuntimes();
   REQUIRE(listResult);

   auto listedRuntimes = listResult.value();
   REQUIRE(listedRuntimes.empty());
}

TEST_CASE("RuntimeStore tests - deleteRuntimes removes all runtimes for a cluster")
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

   REQUIRE(createResult);

   // Delete all runtimes for the cluster
   Error deleteError = store->deleteRuntimes(
      "test-cluster",
      boost::optional<std::string>{"test-resource"});
   REQUIRE_FALSE(deleteError);

   // Verify they're gone
   auto listResult = store->listRuntimes();
   REQUIRE(listResult);

   auto listedRuntimes = listResult.value();
   REQUIRE(listedRuntimes.empty());
}

TEST_CASE("RuntimeStore tests - deleteRuntime fails with invalid ID")
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Attempt to delete non-existent runtime (use valid UUID format for PostgreSQL compatibility)
   Error deleteError = store->deleteRuntime("00000000-0000-0000-0000-000000000000");
   REQUIRE(deleteError);
   REQUIRE(deleteError.getProperty("code") == "no_such_file_or_directory");
}

TEST_CASE("RuntimeStore tests - deleteRuntimes fails with invalid cluster info")
{
   setupDb();

   auto store = createRuntimeStore(getTestDatabaseConnection);

   // Attempt to delete runtimes for non-existent cluster
   Error deleteError = store->deleteRuntimes(
      "non-existent-name",
      boost::none);
   REQUIRE(deleteError);
   REQUIRE(deleteError.getProperty("code") == "no_such_file_or_directory");
}

TEST_CASE("RuntimeStore tests - deleteRuntimes removes runtimes with null resourceId")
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

   REQUIRE(createResult);

   // First, verify both runtimes exist
   auto listResult1 = store->listRuntimes("test-cluster-null-delete", boost::none);
   REQUIRE(listResult1);
   REQUIRE(listResult1.value().size() == 2);
   REQUIRE(listResult1.value()[0].resourceId == boost::none);

   auto listResult2 = store->listRuntimes("test-cluster-null-delete", boost::optional<std::string>{"test-resource-delete"});
   REQUIRE(listResult2);
   REQUIRE(listResult2.value().size() == 1);  // One runtime with resourceId
   REQUIRE(listResult2.value()[0].resourceId == boost::optional<std::string>{"test-resource-delete"});

   // Delete only the runtime with null resourceId
   Error deleteError = store->deleteRuntimes(
      "test-cluster-null-delete",
      boost::none);
   REQUIRE_FALSE(deleteError);

   auto listResult3 = store->listRuntimes("test-cluster-null-delete", boost::none);
   REQUIRE(listResult3);
   REQUIRE(listResult3.value().empty());
}

TEST_CASE("RuntimeStore tests - createRuntimes sets updated_time when updating existing runtime")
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
   REQUIRE(result1);

   auto runtimes1 = result1.value();
   REQUIRE(runtimes1.size() == 1);
   auto runtime1 = runtimes1[0];

   // Verify created_time and updated_time are set
   REQUIRE(!runtime1.createdTime.is_not_a_date_time());
   REQUIRE(!runtime1.updatedTime.is_not_a_date_time());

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
   REQUIRE(result2);

   auto runtimes2 = result2.value();
   REQUIRE(runtimes2.size() == 1);

   auto runtime2 = runtimes2[0];

   // Verify the runtime was updated, not replaced
   REQUIRE(runtime2.runtimeId == runtime1.runtimeId);

   // Verify created_time stayed the same
   REQUIRE(runtime2.createdTime == originalCreatedTime);

   // Verify updated_time was set and is different from the original
   REQUIRE(!runtime2.updatedTime.is_not_a_date_time());
   REQUIRE(runtime2.updatedTime > originalUpdatedTime);
}

} // namespace runtimes
} // namespace server
} // namespace rstudio