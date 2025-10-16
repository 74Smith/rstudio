/*
 * RuntimeJson.hpp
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
#include "Runtime.hpp"
#include <shared_core/json/Json.hpp>
#include <boost/date_time/posix_time/conversion.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace runtimes {

core::Result<json::Object> runtimeCreateToJson(const RuntimeCreate& runtimeCreate)
{
   json::Object jsonObj;

   core::Result<std::string> languageResult = statusToString(runtimeCreate.language);
   if (!languageResult)
      return Unexpected(languageResult.error());

   jsonObj.insert("cluster_name", runtimeCreate.clusterName);
   jsonObj.insert("resource_id", runtimeCreate.resourceId ? json::Value(runtimeCreate.resourceId.value()) : json::Value());
   jsonObj.insert("language", languageResult.value());
   jsonObj.insert("display_name", runtimeCreate.displayName);
   jsonObj.insert("source", runtimeCreate.source);
   jsonObj.insert("path", runtimeCreate.path);
   jsonObj.insert("executable", runtimeCreate.executable);

   return jsonObj;
}

Error jsonToRuntimeCreate(const json::Object& jsonObj, RuntimeCreate& runtimeCreate)
{
   Error error = json::readObject(
      jsonObj,
      "cluster_name", runtimeCreate.clusterName,
      "resource_id", runtimeCreate.resourceId,
      "display_name", runtimeCreate.displayName,
      "source", runtimeCreate.source,
      "path", runtimeCreate.path,
      "executable", runtimeCreate.executable);

   if (error)
      return error;

   std::string languageStr;
   error = json::readObject(jsonObj, "language", languageStr);
   if (error)
      return error;

   core::Result<RuntimeLanguage> languageResult = stringToStatus(languageStr);
   if (!languageResult)
      return languageResult.error();

   runtimeCreate.language = languageResult.value();

   return Success();
}

core::Result<json::Object> runtimeToJson(const Runtime& runtime)
{
   json::Object jsonObj;

   core::Result<std::string> languageResult = statusToString(runtime.language);
   if (!languageResult)
      return Unexpected(languageResult.error());

   
   jsonObj.insert("runtime_id", runtime.runtimeId);
   jsonObj.insert("cluster_name", runtime.clusterName);
   jsonObj.insert("resource_id", runtime.resourceId ? json::Value(runtime.resourceId.value()) : json::Value());
   jsonObj.insert("language", languageResult.value());
   jsonObj.insert("display_name", runtime.displayName);
   jsonObj.insert("source", runtime.source);
   jsonObj.insert("path", runtime.path);
   jsonObj.insert("executable", runtime.executable);
   jsonObj.insert("created_time", boost::posix_time::to_iso_extended_string(runtime.createdTime));
   jsonObj.insert("updated_time", boost::posix_time::to_iso_extended_string(runtime.updatedTime));

   return jsonObj;
}

Error jsonToRuntime(const json::Object& jsonObj, Runtime& runtime)
{
   Error error = json::readObject(
      jsonObj,
      "runtime_id", runtime.runtimeId,
      "cluster_name", runtime.clusterName,
      "resource_id", runtime.resourceId,
      "display_name", runtime.displayName,
      "source", runtime.source,
      "path", runtime.path,
      "executable", runtime.executable);

   if (error)
      return error;

   std::string languageStr;
   error = json::readObject(jsonObj, "language", languageStr);
   if (error)
      return error;

   core::Result<RuntimeLanguage> languageResult = stringToStatus(languageStr);
   if (!languageResult)
      return languageResult.error();

   runtime.language = languageResult.value();

   std::string createdTimeStr, updatedTimeStr;
   error = json::readObject(jsonObj,
                           "created_time", createdTimeStr,
                           "updated_time", updatedTimeStr);
   if (error)
      return error;

   try
   {
      runtime.createdTime = boost::posix_time::from_iso_extended_string(createdTimeStr);
      runtime.updatedTime = boost::posix_time::from_iso_extended_string(updatedTimeStr);
   }
   catch (const std::exception& e)
   {
      return systemError(boost::system::errc::invalid_argument,
                        "Invalid date time format", ERROR_LOCATION);
   }

   return Success();
}

Error jsonToRuntimeList(const json::Object& jsonObj, std::vector<Runtime>& runtimes)
{
   json::Array runtimesArray;
   Error error = json::readObject(jsonObj, "runtimes", runtimesArray);
   if (error)
      return error;

   runtimes.clear();
   runtimes.reserve(runtimesArray.getSize());

   for (size_t i = 0; i < runtimesArray.getSize(); i++)
   {
      // Get array element directly
      json::Value value = runtimesArray[i];
      if (!value.isObject())
         return systemError(boost::system::errc::invalid_argument,
                           "Runtime array element is not an object",
                           ERROR_LOCATION);

      json::Object runtimeObj = value.getObject();

      Runtime runtime;
      error = jsonToRuntime(runtimeObj, runtime);
      if (error)
         return error;

      runtimes.push_back(runtime);
   }

   return Success();
}

core::Result<json::Array> runtimeListToJson(const std::vector<Runtime>& runtimes)
{
   json::Array runtimesArray;
   for (const Runtime& runtime : runtimes)
   {
      core::Result<json::Object> jsonResult = runtimeToJson(runtime);
      if (!jsonResult)
         return Unexpected(jsonResult.error());

      runtimesArray.push_back(jsonResult.value());
   }
   return runtimesArray;
}

} // namespace runtimes
} // namespace server
} // namespace rstudio