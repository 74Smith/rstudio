/*
 * RuntimeJsonTests.cpp
 *
 * Copyright (C) 2025 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
#include <tests/vendor/catch.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include "Runtime.hpp"
#include "RuntimeJson.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace runtimes {

// Common test data setup
namespace {

// Create a standard RuntimeCreate object for tests
RuntimeCreate createTestRuntimeCreate(bool isPython = false, bool nullResourceId = false)
{
   RuntimeCreate runtimeCreate;
   runtimeCreate.clusterName = "test-cluster";
   if (!nullResourceId)
      runtimeCreate.resourceId = "test-resource";
   runtimeCreate.language = isPython ? RuntimeLanguage::Python : RuntimeLanguage::R;
   runtimeCreate.displayName = isPython ? "Test Python Runtime" : "Test Runtime";
   runtimeCreate.source = "user";
   runtimeCreate.path = "/path/to/runtime";
   runtimeCreate.executable = isPython ? "/path/to/python" : "/path/to/r";
   return runtimeCreate;
}

// Create a standard Runtime object for tests
Runtime createTestRuntime(bool isPython = false, bool nullResourceId = false)
{
   Runtime runtime;
   runtime.runtimeId = "runtime-" + std::string(isPython ? "456" : "123");
   runtime.clusterName = "test-cluster";
   if (!nullResourceId)
      runtime.resourceId = "test-resource";
   runtime.language = isPython ? RuntimeLanguage::Python : RuntimeLanguage::R;
   runtime.displayName = isPython ? "Test Python Runtime" : "Test Runtime";
   runtime.source = "user";
   runtime.path = "/path/to/runtime";
   runtime.executable = isPython ? "/path/to/python" : "/path/to/r";
   runtime.createdTime = boost::posix_time::time_from_string("2022-01-01 12:00:00");
   runtime.updatedTime = boost::posix_time::time_from_string("2022-01-02 12:00:00");
   return runtime;
}

// Create a JSON object for RuntimeCreate tests
json::Object createRuntimeCreateJson(bool isPython = false, bool nullResourceId = false)
{
   json::Object jsonObj;
   jsonObj.insert("cluster_name", "test-cluster");
   if (!nullResourceId)
      jsonObj.insert("resource_id", "test-resource");
   jsonObj.insert("language", isPython ? "python" : "r");
   jsonObj.insert("display_name", isPython ? "Test Python Runtime" : "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", isPython ? "/path/to/python" : "/path/to/r");
   return jsonObj;
}

// Create a JSON object for Runtime tests
json::Object createRuntimeJson(bool isPython = false, bool nullResourceId = false)
{
   json::Object jsonObj;
   jsonObj.insert("runtime_id", "runtime-" + std::string(isPython ? "456" : "123"));
   jsonObj.insert("cluster_name", "test-cluster");
   if (!nullResourceId)
      jsonObj.insert("resource_id", "test-resource");
   jsonObj.insert("language", isPython ? "python" : "r");
   jsonObj.insert("display_name", isPython ? "Test Python Runtime" : "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", isPython ? "/path/to/python" : "/path/to/r");
   jsonObj.insert("created_time", "2022-01-01T12:00:00");
   jsonObj.insert("updated_time", "2022-01-02T12:00:00");
   return jsonObj;
}

} // anonymous namespace

TEST_CASE("RuntimeJson tests - RuntimeCreate serialization")
{
   // Create a RuntimeCreate object
   RuntimeCreate runtimeCreate = createTestRuntimeCreate();

   // Serialize to JSON
   core::Result<json::Object> maybeJson = runtimeCreateToJson(runtimeCreate);
   REQUIRE(maybeJson);
   json::Object obj = maybeJson.value();

   // Verify fields
   std::string clusterName, resourceId, displayName, source, path, executable, language;

   Error error = json::readObject(
      obj,
      "cluster_name", clusterName,
      "resource_id", resourceId,
      "display_name", displayName,
      "source", source,
      "path", path,
      "executable", executable,
      "language", language);

   REQUIRE_FALSE(error);

   CHECK(clusterName == "test-cluster");
   CHECK(resourceId == "test-resource");
   CHECK(language == "r");
   CHECK(displayName == "Test Runtime");
   CHECK(source == "user");
   CHECK(path == "/path/to/runtime");
   CHECK(executable == "/path/to/r");
}

TEST_CASE("RuntimeJson tests - RuntimeCreate serialization with null resourceId")
{
   // Create a RuntimeCreate object with null resourceId
   RuntimeCreate runtimeCreate = createTestRuntimeCreate(false, true);

   // Serialize to JSON
   core::Result<json::Object> maybeJson = runtimeCreateToJson(runtimeCreate);
   REQUIRE(maybeJson);
   json::Object obj = maybeJson.value();

   // Verify fields
   std::string clusterName, displayName, source, path, executable, language;

   Error error = json::readObject(
      obj,
      "cluster_name", clusterName,
      "display_name", displayName,
      "source", source,
      "path", path,
      "executable", executable,
      "language", language);

   REQUIRE_FALSE(error);

   CHECK(clusterName == "test-cluster");
   CHECK(language == "r");
   CHECK(displayName == "Test Runtime");
   CHECK(source == "user");
   CHECK(path == "/path/to/runtime");
   CHECK(executable == "/path/to/r");
}

TEST_CASE("RuntimeJson tests - RuntimeCreate deserialization")
{
   // Create a JSON object
   json::Object jsonObj = createRuntimeCreateJson();

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify successful deserialization
   REQUIRE_FALSE(error);

   // Verify fields
   CHECK(runtimeCreate.clusterName == "test-cluster");
   CHECK(runtimeCreate.resourceId.value_or("") == "test-resource");
   CHECK(runtimeCreate.language == RuntimeLanguage::R);
   CHECK(runtimeCreate.displayName == "Test Runtime");
   CHECK(runtimeCreate.source == "user");
   CHECK(runtimeCreate.path == "/path/to/runtime");
   CHECK(runtimeCreate.executable == "/path/to/r");
}

TEST_CASE("RuntimeJson tests - RuntimeCreate deserialization with null resourceId")
{
   // Create a JSON object with null resourceId
   json::Object jsonObj = createRuntimeCreateJson(false, true);

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify successful deserialization
   REQUIRE_FALSE(error);

   // Verify fields
   CHECK(runtimeCreate.clusterName == "test-cluster");
   CHECK_FALSE(runtimeCreate.resourceId.has_value());
   CHECK(runtimeCreate.language == RuntimeLanguage::R);
   CHECK(runtimeCreate.displayName == "Test Runtime");
   CHECK(runtimeCreate.source == "user");
   CHECK(runtimeCreate.path == "/path/to/runtime");
   CHECK(runtimeCreate.executable == "/path/to/r");
}

TEST_CASE("RuntimeJson tests - RuntimeCreate deserialization with Python language")
{
   // Create a JSON object with Python language
   json::Object jsonObj = createRuntimeCreateJson(true);

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify successful deserialization
   REQUIRE_FALSE(error);

   // Verify fields
   CHECK(runtimeCreate.language == RuntimeLanguage::Python);
   CHECK(runtimeCreate.displayName == "Test Python Runtime");
   CHECK(runtimeCreate.executable == "/path/to/python");
}

TEST_CASE("RuntimeJson tests - RuntimeCreate deserialization with invalid language")
{
   // Create a JSON object with invalid language
   json::Object jsonObj;
   jsonObj.insert("cluster_name", "test-cluster");
   jsonObj.insert("resource_id", "test-resource");
   jsonObj.insert("language", "InvalidLanguage");
   jsonObj.insert("display_name", "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", "/path/to/runtime");

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify deserialization failed
   REQUIRE(error);
   CHECK(error.getCode() == boost::system::errc::invalid_argument);
}

TEST_CASE("RuntimeJson tests - RuntimeCreate deserialization with missing fields")
{
   // Create a JSON object with missing fields
   json::Object jsonObj;
   // Missing clusterName
   jsonObj.insert("language", "R");

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify deserialization failed
   REQUIRE(error);
}

TEST_CASE("RuntimeJson tests - Runtime serialization")
{
   // Create a Runtime object
   Runtime runtime = createTestRuntime();

   // Serialize to JSON
   core::Result<json::Object> maybeRuntime = runtimeToJson(runtime);
   REQUIRE(maybeRuntime);
   json::Object jsonObj = maybeRuntime.value();

   // Verify fields
   std::string runtimeId, clusterName, resourceId, language,
               displayName, source, path, executable, createdTime, updatedTime;

   Error error = json::readObject(
      jsonObj,
      "runtime_id", runtimeId,
      "cluster_name", clusterName,
      "resource_id", resourceId,
      "language", language,
      "display_name", displayName,
      "source", source,
      "path", path,
      "executable", executable,
      "created_time", createdTime,
      "updated_time", updatedTime);

   REQUIRE_FALSE(error);

   CHECK(runtimeId == "runtime-123");
   CHECK(clusterName == "test-cluster");
   CHECK(resourceId == "test-resource");
   CHECK(language == "r");
   CHECK(displayName == "Test Runtime");
   CHECK(source == "user");
   CHECK(path == "/path/to/runtime");
   CHECK(executable == "/path/to/r");
   CHECK(createdTime == "2022-01-01T12:00:00");
   CHECK(updatedTime == "2022-01-02T12:00:00");
}

TEST_CASE("RuntimeJson tests - Runtime serialization with null resourceId")
{
   // Create a Runtime object with null resourceId
   Runtime runtime = createTestRuntime(false, true);

   // Serialize to JSON
   core::Result<json::Object> maybeRuntime = runtimeToJson(runtime);
   REQUIRE(maybeRuntime);
   json::Object jsonObj = maybeRuntime.value();

   // Verify fields
   std::string runtimeId, clusterName, language,
               displayName, source, path, executable, createdTime, updatedTime;

   REQUIRE(jsonObj["resource_id"].isNull());

   Error error = json::readObject(
      jsonObj,
      "runtime_id", runtimeId,
      "cluster_name", clusterName,
      "language", language,
      "display_name", displayName,
      "source", source,
      "path", path,
      "executable", executable,
      "created_time", createdTime,
      "updated_time", updatedTime);

   REQUIRE_FALSE(error);

   CHECK(runtimeId == "runtime-123");
   CHECK(clusterName == "test-cluster");
   CHECK(language == "r");
   CHECK(displayName == "Test Runtime");
   CHECK(source == "user");
   CHECK(path == "/path/to/runtime");
   CHECK(executable == "/path/to/r");
   CHECK(createdTime == "2022-01-01T12:00:00");
   CHECK(updatedTime == "2022-01-02T12:00:00");
}

TEST_CASE("RuntimeJson tests - Runtime serialization with Python language")
{
   // Create a Runtime object with Python language
   Runtime runtime = createTestRuntime(true);

   // Serialize to JSON
   core::Result<json::Object> maybeRuntime = runtimeToJson(runtime);
   REQUIRE(maybeRuntime);
   json::Object jsonObj = maybeRuntime.value();

   // Verify fields
   std::string language, displayName, executable;

   Error error = json::readObject(
      jsonObj,
      "language", language,
      "display_name", displayName,
      "executable", executable);

   REQUIRE_FALSE(error);

   CHECK(language == "python");
   CHECK(displayName == "Test Python Runtime");
   CHECK(executable == "/path/to/python");
}

TEST_CASE("RuntimeJson tests - Runtime deserialization")
{
   // Create a JSON object
   json::Object jsonObj = createRuntimeJson();

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify successful deserialization
   REQUIRE_FALSE(error);

   // Verify fields
   CHECK(runtime.runtimeId == "runtime-123");
   CHECK(runtime.clusterName == "test-cluster");
   CHECK(runtime.resourceId.value_or("") == "test-resource");
   CHECK(runtime.language == RuntimeLanguage::R);
   CHECK(runtime.displayName == "Test Runtime");
   CHECK(runtime.source == "user");
   CHECK(runtime.path == "/path/to/runtime");
   CHECK(runtime.executable == "/path/to/r");
   CHECK(runtime.createdTime == boost::posix_time::time_from_string("2022-01-01 12:00:00"));
   CHECK(runtime.updatedTime == boost::posix_time::time_from_string("2022-01-02 12:00:00"));
}

TEST_CASE("RuntimeJson tests - Runtime deserialization with null resourceId")
{
   // Create a JSON object with null resourceId
   json::Object jsonObj = createRuntimeJson(false, true);

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify successful deserialization
   REQUIRE_FALSE(error);

   // Verify fields
   CHECK(runtime.runtimeId == "runtime-123");
   CHECK(runtime.clusterName == "test-cluster");
   CHECK_FALSE(runtime.resourceId.has_value());
   CHECK(runtime.language == RuntimeLanguage::R);
   CHECK(runtime.displayName == "Test Runtime");
   CHECK(runtime.source == "user");
   CHECK(runtime.path == "/path/to/runtime");
   CHECK(runtime.executable == "/path/to/r");
   CHECK(runtime.createdTime == boost::posix_time::time_from_string("2022-01-01 12:00:00"));
   CHECK(runtime.updatedTime == boost::posix_time::time_from_string("2022-01-02 12:00:00"));
}

TEST_CASE("RuntimeJson tests - Runtime deserialization with Python language")
{
   // Create a JSON object with Python language
   json::Object jsonObj = createRuntimeJson(true);

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify successful deserialization
   REQUIRE_FALSE(error);

   // Verify fields
   CHECK(runtime.language == RuntimeLanguage::Python);
   CHECK(runtime.displayName == "Test Python Runtime");
   CHECK(runtime.executable == "/path/to/python");
}

TEST_CASE("RuntimeJson tests - Runtime deserialization with invalid language")
{
   // Create a JSON object with invalid language
   json::Object jsonObj;
   jsonObj.insert("runtime_id", "runtime-123");
   jsonObj.insert("cluster_name", "test-cluster");
   jsonObj.insert("resource_id", "test-resource");
   jsonObj.insert("language", "InvalidLanguage");
   jsonObj.insert("display_name", "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", "/path/to/runtime");
   jsonObj.insert("created_time", "2022-01-01T12:00:00");
   jsonObj.insert("updated_time", "2022-01-02T12:00:00");

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify deserialization failed
   REQUIRE(error);
   CHECK(error.getCode() == boost::system::errc::invalid_argument);
}

TEST_CASE("RuntimeJson tests - Runtime deserialization with missing fields")
{
   // Create a JSON object with missing fields
   json::Object jsonObj;
   jsonObj.insert("runtime_id", "runtime-123");
   // Missing clusterName
   jsonObj.insert("language", "R");

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify deserialization failed
   REQUIRE(error);
}

TEST_CASE("RuntimeJson tests - Runtime deserialization with invalid date format")
{
   // Create a JSON object with invalid date format
   json::Object jsonObj;
   jsonObj.insert("runtime_id", "runtime-123");
   jsonObj.insert("cluster_name", "test-cluster");
   jsonObj.insert("resource_id", "test-resource");
   jsonObj.insert("language", "R");
   jsonObj.insert("display_name", "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", "/path/to/r");
   jsonObj.insert("created_time", "invalid-date");
   jsonObj.insert("updated_time", "2022-01-02T12:00:00");

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify deserialization failed
   REQUIRE(error);
   CHECK(error.getCode() == boost::system::errc::invalid_argument);
}

TEST_CASE("RuntimeJson tests - Runtime list serialization")
{
   // Create a vector of Runtime objects
   std::vector<Runtime> runtimes;
   runtimes.push_back(createTestRuntime(false));
   runtimes.push_back(createTestRuntime(true));

   // Serialize to JSON array
   core::Result<core::json::Array> maybeRuntimesArray = runtimeListToJson(runtimes);
   REQUIRE(maybeRuntimesArray);
   json::Array runtimesArray = maybeRuntimesArray.value();

   // Verify fields
   CHECK(runtimesArray.getSize() == 2);

   // Check that elements are objects
   CHECK(runtimesArray[0].isObject());
   CHECK(runtimesArray[1].isObject());

   // Check runtime properties
   CHECK(runtimesArray[0].getObject()["runtime_id"].getString() == "runtime-123");
   CHECK(runtimesArray[1].getObject()["runtime_id"].getString() == "runtime-456");
}

TEST_CASE("RuntimeJson tests - Runtime list deserialization")
{
   // Create a JSON object for runtime list
   json::Object jsonObj;
   jsonObj.insert("count", 2);

   json::Array runtimesArray;
   runtimesArray.push_back(createRuntimeJson(false));
   runtimesArray.push_back(createRuntimeJson(true));
   jsonObj.insert("runtimes", runtimesArray);

   // Deserialize from JSON
   std::vector<Runtime> runtimes;
   Error error = jsonToRuntimeList(jsonObj, runtimes);

   // Verify successful deserialization
   REQUIRE_FALSE(error);
   CHECK(runtimes.size() == 2);
   CHECK(runtimes[0].language == RuntimeLanguage::R);
   CHECK(runtimes[1].language == RuntimeLanguage::Python);
}

} // namespace runtimes
} // namespace server
} // namespace rstudio