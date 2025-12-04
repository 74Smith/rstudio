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
#include <gtest/gtest.h>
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
   jsonObj.insert("clusterName", "test-cluster");
   if (!nullResourceId)
      jsonObj.insert("resourceId", "test-resource");
   jsonObj.insert("language", isPython ? "python" : "r");
   jsonObj.insert("displayName", isPython ? "Test Python Runtime" : "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", isPython ? "/path/to/python" : "/path/to/r");
   return jsonObj;
}

// Create a JSON object for Runtime tests
json::Object createRuntimeJson(bool isPython = false, bool nullResourceId = false)
{
   json::Object jsonObj;
   jsonObj.insert("runtimeId", "runtime-" + std::string(isPython ? "456" : "123"));
   jsonObj.insert("clusterName", "test-cluster");
   if (!nullResourceId)
      jsonObj.insert("resourceId", "test-resource");
   jsonObj.insert("language", isPython ? "python" : "r");
   jsonObj.insert("displayName", isPython ? "Test Python Runtime" : "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", isPython ? "/path/to/python" : "/path/to/r");
   jsonObj.insert("createdTime", "2022-01-01T12:00:00");
   jsonObj.insert("updatedTime", "2022-01-02T12:00:00");
   return jsonObj;
}

} // anonymous namespace

TEST(RuntimeJsonTests, RuntimeCreate_serialization)
{
   // Create a RuntimeCreate object
   RuntimeCreate runtimeCreate = createTestRuntimeCreate();

   // Serialize to JSON
   core::Result<json::Object> maybeJson = runtimeCreateToJson(runtimeCreate);
   ASSERT_TRUE(maybeJson);
   json::Object obj = maybeJson.value();

   // Verify fields
   std::string clusterName, resourceId, displayName, source, path, executable, language;

   Error error = json::readObject(
      obj,
      "clusterName", clusterName,
      "resourceId", resourceId,
      "displayName", displayName,
      "source", source,
      "path", path,
      "executable", executable,
      "language", language);

   ASSERT_FALSE(error);

   EXPECT_EQ(clusterName, "test-cluster");
   EXPECT_EQ(resourceId, "test-resource");
   EXPECT_EQ(language, "r");
   EXPECT_EQ(displayName, "Test Runtime");
   EXPECT_EQ(source, "user");
   EXPECT_EQ(path, "/path/to/runtime");
   EXPECT_EQ(executable, "/path/to/r");
}

TEST(RuntimeJsonTests, RuntimeCreate_serialization_with_null_resourceId)
{
   // Create a RuntimeCreate object with null resourceId
   RuntimeCreate runtimeCreate = createTestRuntimeCreate(false, true);

   // Serialize to JSON
   core::Result<json::Object> maybeJson = runtimeCreateToJson(runtimeCreate);
   ASSERT_TRUE(maybeJson);
   json::Object obj = maybeJson.value();

   // Verify fields
   std::string clusterName, displayName, source, path, executable, language;

   Error error = json::readObject(
      obj,
      "clusterName", clusterName,
      "displayName", displayName,
      "source", source,
      "path", path,
      "executable", executable,
      "language", language);

   ASSERT_FALSE(error);

   EXPECT_EQ(clusterName, "test-cluster");
   EXPECT_EQ(language, "r");
   EXPECT_EQ(displayName, "Test Runtime");
   EXPECT_EQ(source, "user");
   EXPECT_EQ(path, "/path/to/runtime");
   EXPECT_EQ(executable, "/path/to/r");
}

TEST(RuntimeJsonTests, RuntimeCreate_deserialization)
{
   // Create a JSON object
   json::Object jsonObj = createRuntimeCreateJson();

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify successful deserialization
   ASSERT_FALSE(error);

   // Verify fields
   EXPECT_EQ(runtimeCreate.clusterName, "test-cluster");
   EXPECT_EQ(runtimeCreate.resourceId.value_or(""), "test-resource");
   EXPECT_EQ(runtimeCreate.language, RuntimeLanguage::R);
   EXPECT_EQ(runtimeCreate.displayName, "Test Runtime");
   EXPECT_EQ(runtimeCreate.source, "user");
   EXPECT_EQ(runtimeCreate.path, "/path/to/runtime");
   EXPECT_EQ(runtimeCreate.executable, "/path/to/r");
}

TEST(RuntimeJsonTests, RuntimeCreate_deserialization_with_null_resourceId)
{
   // Create a JSON object with null resourceId
   json::Object jsonObj = createRuntimeCreateJson(false, true);

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify successful deserialization
   ASSERT_FALSE(error);

   // Verify fields
   EXPECT_EQ(runtimeCreate.clusterName, "test-cluster");
   EXPECT_FALSE(runtimeCreate.resourceId.has_value());
   EXPECT_EQ(runtimeCreate.language, RuntimeLanguage::R);
   EXPECT_EQ(runtimeCreate.displayName, "Test Runtime");
   EXPECT_EQ(runtimeCreate.source, "user");
   EXPECT_EQ(runtimeCreate.path, "/path/to/runtime");
   EXPECT_EQ(runtimeCreate.executable, "/path/to/r");
}

TEST(RuntimeJsonTests, RuntimeCreate_deserialization_with_Python_language)
{
   // Create a JSON object with Python language
   json::Object jsonObj = createRuntimeCreateJson(true);

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify successful deserialization
   ASSERT_FALSE(error);

   // Verify fields
   EXPECT_EQ(runtimeCreate.language, RuntimeLanguage::Python);
   EXPECT_EQ(runtimeCreate.displayName, "Test Python Runtime");
   EXPECT_EQ(runtimeCreate.executable, "/path/to/python");
}

TEST(RuntimeJsonTests, RuntimeCreate_deserialization_with_invalid_language)
{
   // Create a JSON object with invalid language
   json::Object jsonObj;
   jsonObj.insert("clusterName", "test-cluster");
   jsonObj.insert("resourceId", "test-resource");
   jsonObj.insert("language", "InvalidLanguage");
   jsonObj.insert("displayName", "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", "/path/to/runtime");

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify deserialization failed
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), boost::system::errc::invalid_argument);
}

TEST(RuntimeJsonTests, RuntimeCreate_deserialization_with_missing_fields)
{
   // Create a JSON object with missing fields
   json::Object jsonObj;
   // Missing clusterName
   jsonObj.insert("language", "R");

   // Deserialize from JSON
   RuntimeCreate runtimeCreate;
   Error error = jsonToRuntimeCreate(jsonObj, runtimeCreate);

   // Verify deserialization failed
   ASSERT_TRUE(error);
}

TEST(RuntimeJsonTests, Runtime_serialization)
{
   // Create a Runtime object
   Runtime runtime = createTestRuntime();

   // Serialize to JSON
   core::Result<json::Object> maybeRuntime = runtimeToJson(runtime);
   ASSERT_TRUE(maybeRuntime);
   json::Object jsonObj = maybeRuntime.value();

   // Verify fields
   std::string runtimeId, clusterName, resourceId, language,
               displayName, source, path, executable, createdTime, updatedTime;

   Error error = json::readObject(
      jsonObj,
      "runtimeId", runtimeId,
      "clusterName", clusterName,
      "resourceId", resourceId,
      "language", language,
      "displayName", displayName,
      "source", source,
      "path", path,
      "executable", executable,
      "createdTime", createdTime,
      "updatedTime", updatedTime);

   ASSERT_FALSE(error);

   EXPECT_EQ(runtimeId, "runtime-123");
   EXPECT_EQ(clusterName, "test-cluster");
   EXPECT_EQ(resourceId, "test-resource");
   EXPECT_EQ(language, "r");
   EXPECT_EQ(displayName, "Test Runtime");
   EXPECT_EQ(source, "user");
   EXPECT_EQ(path, "/path/to/runtime");
   EXPECT_EQ(executable, "/path/to/r");
   EXPECT_EQ(createdTime, "2022-01-01T12:00:00");
   EXPECT_EQ(updatedTime, "2022-01-02T12:00:00");
}

TEST(RuntimeJsonTests, Runtime_serialization_with_null_resourceId)
{
   // Create a Runtime object with null resourceId
   Runtime runtime = createTestRuntime(false, true);

   // Serialize to JSON
   core::Result<json::Object> maybeRuntime = runtimeToJson(runtime);
   ASSERT_TRUE(maybeRuntime);
   json::Object jsonObj = maybeRuntime.value();

   // Verify fields
   std::string runtimeId, clusterName, language,
               displayName, source, path, executable, createdTime, updatedTime;

   ASSERT_TRUE(jsonObj["resourceId"].isNull());

   Error error = json::readObject(
      jsonObj,
      "runtimeId", runtimeId,
      "clusterName", clusterName,
      "language", language,
      "displayName", displayName,
      "source", source,
      "path", path,
      "executable", executable,
      "createdTime", createdTime,
      "updatedTime", updatedTime);

   ASSERT_FALSE(error);

   EXPECT_EQ(runtimeId, "runtime-123");
   EXPECT_EQ(clusterName, "test-cluster");
   EXPECT_EQ(language, "r");
   EXPECT_EQ(displayName, "Test Runtime");
   EXPECT_EQ(source, "user");
   EXPECT_EQ(path, "/path/to/runtime");
   EXPECT_EQ(executable, "/path/to/r");
   EXPECT_EQ(createdTime, "2022-01-01T12:00:00");
   EXPECT_EQ(updatedTime, "2022-01-02T12:00:00");
}

TEST(RuntimeJsonTests, Runtime_serialization_with_Python_language)
{
   // Create a Runtime object with Python language
   Runtime runtime = createTestRuntime(true);

   // Serialize to JSON
   core::Result<json::Object> maybeRuntime = runtimeToJson(runtime);
   ASSERT_TRUE(maybeRuntime);
   json::Object jsonObj = maybeRuntime.value();

   // Verify fields
   std::string language, displayName, executable;

   Error error = json::readObject(
      jsonObj,
      "language", language,
      "displayName", displayName,
      "executable", executable);

   ASSERT_FALSE(error);

   EXPECT_EQ(language, "python");
   EXPECT_EQ(displayName, "Test Python Runtime");
   EXPECT_EQ(executable, "/path/to/python");
}

TEST(RuntimeJsonTests, Runtime_deserialization)
{
   // Create a JSON object
   json::Object jsonObj = createRuntimeJson();

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify successful deserialization
   ASSERT_FALSE(error);

   // Verify fields
   EXPECT_EQ(runtime.runtimeId, "runtime-123");
   EXPECT_EQ(runtime.clusterName, "test-cluster");
   EXPECT_EQ(runtime.resourceId.value_or(""), "test-resource");
   EXPECT_EQ(runtime.language, RuntimeLanguage::R);
   EXPECT_EQ(runtime.displayName, "Test Runtime");
   EXPECT_EQ(runtime.source, "user");
   EXPECT_EQ(runtime.path, "/path/to/runtime");
   EXPECT_EQ(runtime.executable, "/path/to/r");
   EXPECT_EQ(runtime.createdTime, boost::posix_time::time_from_string("2022-01-01 12:00:00"));
   EXPECT_EQ(runtime.updatedTime, boost::posix_time::time_from_string("2022-01-02 12:00:00"));
}

TEST(RuntimeJsonTests, Runtime_deserialization_with_null_resourceId)
{
   // Create a JSON object with null resourceId
   json::Object jsonObj = createRuntimeJson(false, true);

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify successful deserialization
   ASSERT_FALSE(error);

   // Verify fields
   EXPECT_EQ(runtime.runtimeId, "runtime-123");
   EXPECT_EQ(runtime.clusterName, "test-cluster");
   EXPECT_FALSE(runtime.resourceId.has_value());
   EXPECT_EQ(runtime.language, RuntimeLanguage::R);
   EXPECT_EQ(runtime.displayName, "Test Runtime");
   EXPECT_EQ(runtime.source, "user");
   EXPECT_EQ(runtime.path, "/path/to/runtime");
   EXPECT_EQ(runtime.executable, "/path/to/r");
   EXPECT_EQ(runtime.createdTime, boost::posix_time::time_from_string("2022-01-01 12:00:00"));
   EXPECT_EQ(runtime.updatedTime, boost::posix_time::time_from_string("2022-01-02 12:00:00"));
}

TEST(RuntimeJsonTests, Runtime_deserialization_with_Python_language)
{
   // Create a JSON object with Python language
   json::Object jsonObj = createRuntimeJson(true);

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify successful deserialization
   ASSERT_FALSE(error);

   // Verify fields
   EXPECT_EQ(runtime.language, RuntimeLanguage::Python);
   EXPECT_EQ(runtime.displayName, "Test Python Runtime");
   EXPECT_EQ(runtime.executable, "/path/to/python");
}

TEST(RuntimeJsonTests, Runtime_deserialization_with_invalid_language)
{
   // Create a JSON object with invalid language
   json::Object jsonObj;
   jsonObj.insert("runtimeId", "runtime-123");
   jsonObj.insert("clusterName", "test-cluster");
   jsonObj.insert("resourceId", "test-resource");
   jsonObj.insert("language", "InvalidLanguage");
   jsonObj.insert("displayName", "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", "/path/to/runtime");
   jsonObj.insert("createdTime", "2022-01-01T12:00:00");
   jsonObj.insert("updatedTime", "2022-01-02T12:00:00");

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify deserialization failed
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), boost::system::errc::invalid_argument);
}

TEST(RuntimeJsonTests, Runtime_deserialization_with_missing_fields)
{
   // Create a JSON object with missing fields
   json::Object jsonObj;
   jsonObj.insert("runtimeId", "runtime-123");
   // Missing clusterName
   jsonObj.insert("language", "R");

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify deserialization failed
   ASSERT_TRUE(error);
}

TEST(RuntimeJsonTests, Runtime_deserialization_with_invalid_date_format)
{
   // Create a JSON object with invalid date format
   json::Object jsonObj;
   jsonObj.insert("runtimeId", "runtime-123");
   jsonObj.insert("clusterName", "test-cluster");
   jsonObj.insert("resourceId", "test-resource");
   jsonObj.insert("language", "R");
   jsonObj.insert("displayName", "Test Runtime");
   jsonObj.insert("source", "user");
   jsonObj.insert("path", "/path/to/runtime");
   jsonObj.insert("executable", "/path/to/r");
   jsonObj.insert("createdTime", "invalid-date");
   jsonObj.insert("updatedTime", "2022-01-02T12:00:00");

   // Deserialize from JSON
   Runtime runtime;
   Error error = jsonToRuntime(jsonObj, runtime);

   // Verify deserialization failed
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), boost::system::errc::invalid_argument);
}

TEST(RuntimeJsonTests, Runtime_list_serialization)
{
   // Create a vector of Runtime objects
   std::vector<Runtime> runtimes;
   runtimes.push_back(createTestRuntime(false));
   runtimes.push_back(createTestRuntime(true));

   // Serialize to JSON array
   core::Result<core::json::Array> maybeRuntimesArray = runtimeListToJson(runtimes);
   ASSERT_TRUE(maybeRuntimesArray);
   json::Array runtimesArray = maybeRuntimesArray.value();

   // Verify fields
   EXPECT_EQ(runtimesArray.getSize(), 2);

   // Check that elements are objects
   EXPECT_TRUE(runtimesArray[0].isObject());
   EXPECT_TRUE(runtimesArray[1].isObject());

   // Check runtime properties
   EXPECT_EQ(runtimesArray[0].getObject()["runtimeId"].getString(), "runtime-123");
   EXPECT_EQ(runtimesArray[1].getObject()["runtimeId"].getString(), "runtime-456");
}

TEST(RuntimeJsonTests, Runtime_list_deserialization)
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
   ASSERT_FALSE(error);
   EXPECT_EQ(runtimes.size(), 2);
   EXPECT_EQ(runtimes[0].language, RuntimeLanguage::R);
   EXPECT_EQ(runtimes[1].language, RuntimeLanguage::Python);
}

} // namespace runtimes
} // namespace server
} // namespace rstudio
