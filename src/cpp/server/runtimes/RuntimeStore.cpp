/*
 * RuntimeStore.cpp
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
#include "RuntimeStore.hpp"
#include "RuntimeJson.hpp"
#include <core/Database.hpp>
#include <core/system/System.hpp>
#include <core/DateTime.hpp>
#include <shared_core/Error.hpp>
#include <boost/make_shared.hpp>
#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace runtimes {

// SQL statement constants and helper functions
namespace {
   const std::string TABLE_NAME = "cluster_runtimes";

   const std::string COL_RUNTIME_ID = "runtime_id";
   const std::string COL_CLUSTER_NAME = "cluster_name";
   const std::string COL_RESOURCE_ID = "resource_id";
   const std::string COL_LANGUAGE = "language";
   const std::string COL_DISPLAY_NAME = "display_name";
   const std::string COL_SOURCE = "source";
   const std::string COL_PATH = "path";
   const std::string COL_EXECUTABLE = "executable";
   const std::string COL_CREATED_TIME = "created_time";
   const std::string COL_UPDATED_TIME = "updated_time";

   const std::string PARAM_RUNTIME_ID = ":" + COL_RUNTIME_ID;
   const std::string PARAM_CLUSTER_NAME = ":" + COL_CLUSTER_NAME;
   const std::string PARAM_RESOURCE_ID = ":" + COL_RESOURCE_ID;
   const std::string PARAM_LANGUAGE = ":" + COL_LANGUAGE;
   const std::string PARAM_DISPLAY_NAME = ":" + COL_DISPLAY_NAME;
   const std::string PARAM_SOURCE = ":" + COL_SOURCE;
   const std::string PARAM_PATH = ":" + COL_PATH;
   const std::string PARAM_EXECUTABLE = ":" + COL_EXECUTABLE;

   const std::string SELECT_ALL_FIELDS =
      "SELECT " + COL_RUNTIME_ID + ", " + COL_CLUSTER_NAME + ", "
      + COL_RESOURCE_ID + ", " + COL_LANGUAGE + ", " + COL_DISPLAY_NAME + ", "
      + COL_SOURCE + ", " + COL_PATH + ", " + COL_EXECUTABLE + ", "
      + COL_CREATED_TIME + ", " + COL_UPDATED_TIME + " FROM " + TABLE_NAME;

   const std::string SELECT_BY_RUNTIME_ID =
      SELECT_ALL_FIELDS + " WHERE " + COL_RUNTIME_ID + " = " + PARAM_RUNTIME_ID;

   const std::string SELECT_BY_CLUSTER =
      SELECT_ALL_FIELDS + " WHERE "
      + COL_CLUSTER_NAME + " = " + PARAM_CLUSTER_NAME + " ORDER BY " + COL_PATH;

   const std::string SELECT_BY_CLUSTER_WITH_RESOURCE_ID =
      SELECT_ALL_FIELDS + " WHERE "
      + COL_CLUSTER_NAME + " = " + PARAM_CLUSTER_NAME + " AND "
      + COL_RESOURCE_ID + " = " + PARAM_RESOURCE_ID + " ORDER BY " + COL_PATH;

   const std::string INSERT_RUNTIME =
      "INSERT INTO " + TABLE_NAME + " ("
      + COL_RUNTIME_ID + ", " + COL_CLUSTER_NAME + ", "
      + COL_RESOURCE_ID + ", " + COL_LANGUAGE + ", " + COL_DISPLAY_NAME + ", "
      + COL_SOURCE + ", " + COL_PATH + ", " + COL_EXECUTABLE + ") "
      + "VALUES (" + PARAM_RUNTIME_ID + ", " + PARAM_CLUSTER_NAME + ", "
      + PARAM_RESOURCE_ID + ", " + PARAM_LANGUAGE + ", "
      + PARAM_DISPLAY_NAME + ", " + PARAM_SOURCE + ", " + PARAM_PATH + ", " + PARAM_EXECUTABLE + ")";

   const std::string UPDATE_RUNTIME =
      "UPDATE " + TABLE_NAME + " SET "
      + COL_LANGUAGE + " = " + PARAM_LANGUAGE + ", "
      + COL_DISPLAY_NAME + " = " + PARAM_DISPLAY_NAME + ", "
      + COL_SOURCE + " = " + PARAM_SOURCE + ", "
      + COL_EXECUTABLE + " = " + PARAM_EXECUTABLE + " "
      + "WHERE " + COL_RUNTIME_ID + " = " + PARAM_RUNTIME_ID;

   const std::string DELETE_BY_RUNTIME_ID =
      "DELETE FROM " + TABLE_NAME + " WHERE " + COL_RUNTIME_ID + " = " + PARAM_RUNTIME_ID;

   const std::string DELETE_BY_CLUSTER =
      "DELETE FROM " + TABLE_NAME + " WHERE "
      + COL_CLUSTER_NAME + " = " + PARAM_CLUSTER_NAME;
   
   const std::string DELETE_BY_CLUSTER_WITH_RESOURCE_ID =
      "DELETE FROM " + TABLE_NAME + " WHERE "
      + COL_CLUSTER_NAME + " = " + PARAM_CLUSTER_NAME + " AND "
      + COL_RESOURCE_ID + " = " + PARAM_RESOURCE_ID;

core::Result<Runtime> rowToRuntime(const database::Row& row)
{
   std::string runtime_id = row.get<std::string>(COL_RUNTIME_ID);
   std::string cluster_name = row.get<std::string>(COL_CLUSTER_NAME);
   std::string language = row.get<std::string>(COL_LANGUAGE);
   std::string display_name = row.get<std::string>(COL_DISPLAY_NAME);
   std::string source = row.get<std::string>(COL_SOURCE);
   std::string path = row.get<std::string>(COL_PATH);
   std::string executable = row.get<std::string>(COL_EXECUTABLE);
   std::string created_time = row.get<std::string>(COL_CREATED_TIME);
   std::string updated_time = row.get<std::string>(COL_UPDATED_TIME, "");

   // unpack resource ID, which may be null
   boost::optional <std::string> resourceId;
   soci::indicator resourceIdInd = row.get_indicator(COL_RESOURCE_ID);
   if (resourceIdInd != soci::i_null)
   {
      resourceId = row.get<std::string>(COL_RESOURCE_ID);
   } else {
      resourceId = boost::none;
   }

   // unpack language
   core::Result<RuntimeLanguage> languageResult = stringToStatus(language);
   if (!languageResult)
   {
      return Unexpected(languageResult.error());
   }

   boost::posix_time::ptime createdTime;
   if (!date_time::parseUtcTimeFromIso8601String(created_time, &createdTime))
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                                  "Invalid created time: " + created_time,
                                  ERROR_LOCATION));
   }

   Runtime runtime;
   runtime.runtimeId = runtime_id;
   runtime.clusterName = cluster_name;
   runtime.resourceId = resourceId;
   runtime.language = languageResult.value();
   runtime.displayName = display_name;
   runtime.source = source;
   runtime.path = path;
   runtime.executable = executable;
   runtime.createdTime = createdTime;

   if (!updated_time.empty())
   {
      boost::posix_time::ptime updatedTime;
      if (!date_time::parseUtcTimeFromIso8601String(updated_time, &updatedTime))
      {
         return Unexpected(systemError(boost::system::errc::invalid_argument,
                                     "Invalid updated time: " + updated_time,
                                     ERROR_LOCATION));
      }
      runtime.updatedTime = updatedTime;
   }
   else
   {
      runtime.updatedTime = runtime.createdTime;
   }

   return runtime;
}
} // anonymous namespace

class RuntimeStoreImpl : public RuntimeStore
{
public:
   RuntimeStoreImpl(boost::function<boost::shared_ptr<core::database::IConnection>()> connectionProvider)
      : connectionProvider_(connectionProvider)
   {
   }

   core::Result<std::vector<Runtime>> createRuntimes(const std::vector<RuntimeCreate>& runtimeCreates) override
   {
      if (runtimeCreates.empty())
      {
         return Unexpected(systemError(boost::system::errc::invalid_argument,
                                      "No runtime specifications provided",
                                      ERROR_LOCATION));
      }

      const auto connection = connectionProvider_();
      if (!connection)
      {
         return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                                      "Failed to get database connection",
                                      ERROR_LOCATION));
      }

      // Build database-specific NULL-safe equality comparison for resource_id
      std::string nullSafeCompare;
      if (connection->driver() == database::Driver::Sqlite)
      {
         // SQLite uses IS for NULL-safe equality
         nullSafeCompare = COL_RESOURCE_ID + " IS " + PARAM_RESOURCE_ID;
      }
      else
      {
         // PostgreSQL uses IS NOT DISTINCT FROM
         nullSafeCompare = COL_RESOURCE_ID + " IS NOT DISTINCT FROM " + PARAM_RESOURCE_ID;
      }

      std::string selectRuntimeByClusterPath =
         "SELECT " + COL_RUNTIME_ID + " FROM " + TABLE_NAME + " WHERE "
         + COL_CLUSTER_NAME + " = " + PARAM_CLUSTER_NAME + " AND "
         + nullSafeCompare + " AND "
         + COL_PATH + " = " + PARAM_PATH;

      Transaction transaction(connection);
      Error error;

      for (const RuntimeCreate& runtimeCreate : runtimeCreates)
      {
         core::Result<std::string> maybeLanguageStr = statusToString(runtimeCreate.language);
         if (!maybeLanguageStr)
         {
            return Unexpected(maybeLanguageStr.error());
         }

         std::string languageStr = maybeLanguageStr.value();
         std::string existingRuntimeId;
         Query checkQuery = connection->query(selectRuntimeByClusterPath)
            .withInput(runtimeCreate.clusterName, COL_CLUSTER_NAME)
            .withOptionalInput(runtimeCreate.resourceId, COL_RESOURCE_ID)
            .withInput(runtimeCreate.path, COL_PATH)
            .withOutput(existingRuntimeId);

         error = connection->execute(checkQuery);
         if (error)
         {
            return Unexpected(systemError(boost::system::errc::io_error,
                                         "Failed to check for existing runtime",
                                         error, ERROR_LOCATION));
         }

         std::string runtimeId = existingRuntimeId;
         if (runtimeId.empty())
         {
            runtimeId = boost::uuids::to_string(boost::uuids::random_generator()());
         }

         Query upsertQuery = connection->query("");
         if (!existingRuntimeId.empty())
         {
            upsertQuery = connection->query(UPDATE_RUNTIME)
               .withInput(languageStr, COL_LANGUAGE)
               .withInput(runtimeCreate.displayName, COL_DISPLAY_NAME)
               .withInput(runtimeCreate.source, COL_SOURCE)
               .withInput(runtimeCreate.executable, COL_EXECUTABLE)
               .withInput(runtimeId, COL_RUNTIME_ID);
         }
         else
         {
            upsertQuery = connection->query(INSERT_RUNTIME)
               .withInput(runtimeId, COL_RUNTIME_ID)
               .withInput(runtimeCreate.clusterName, COL_CLUSTER_NAME)
               .withOptionalInput(runtimeCreate.resourceId, COL_RESOURCE_ID)
               .withInput(languageStr, COL_LANGUAGE)
               .withInput(runtimeCreate.displayName, COL_DISPLAY_NAME)
               .withInput(runtimeCreate.source, COL_SOURCE)
               .withInput(runtimeCreate.path, COL_PATH)
               .withInput(runtimeCreate.executable, COL_EXECUTABLE);
         }

         Error error = connection->execute(upsertQuery);
         if (error)
         {
            return Unexpected(error);
         }
      }

      std::vector<std::string> runtimeIds;
      for (const RuntimeCreate& runtimeCreate : runtimeCreates)
      {
         std::string runtimeId;
         Query idQuery = connection->query(selectRuntimeByClusterPath)
            .withInput(runtimeCreate.clusterName, COL_CLUSTER_NAME)
            .withOptionalInput(runtimeCreate.resourceId, COL_RESOURCE_ID)
            .withInput(runtimeCreate.path, COL_PATH)
            .withOutput(runtimeId);

         error = connection->execute(idQuery);
         if (error)
         {
            return Unexpected(systemError(boost::system::errc::io_error,
                                         "Failed to retrieve runtime ID",
                                         error, ERROR_LOCATION));
         }

         if (!runtimeId.empty())
         {
            runtimeIds.push_back(runtimeId);
         }
      }

      std::vector<Runtime> results;

      for (const std::string& runtimeId : runtimeIds)
      {
         // Instead of direct fetching, use the rowToRuntime function which properly handles NULL values
         Query selectQuery = connection->query(SELECT_BY_RUNTIME_ID)
            .withInput(runtimeId, COL_RUNTIME_ID);

         Rowset rows;
         error = connection->execute(selectQuery, rows);
         if (error)
         {
            return Unexpected(systemError(boost::system::errc::io_error,
                                        "Failed to get runtime by ID",
                                        error, ERROR_LOCATION));
         }

         // Should return exactly one row
         RowsetIterator it = rows.begin();
         if (it == rows.end())
         {
            return Unexpected(systemError(boost::system::errc::no_such_file_or_directory,
                                        "Runtime with ID " + runtimeId + " not found",
                                        ERROR_LOCATION));
         }

         // Convert the row to a Runtime object
         core::Result<Runtime> runtimeResult = rowToRuntime(*it);
         if (!runtimeResult)
         {
            return Unexpected(runtimeResult.error());
         }

         // Add the runtime to the results
         results.push_back(runtimeResult.value());
      }

      transaction.commit();

      return results;
   }

   Error deleteRuntime(const std::string& runtime_id) override
   {
      const auto connection = connectionProvider_();
      if (!connection)
      {
         return systemError(boost::system::errc::resource_unavailable_try_again,
                           "Failed to get database connection",
                           ERROR_LOCATION);
      }

      const std::string& runtimeIdStr = runtime_id;

      Transaction transaction(connection);

      Error error;

      Query deleteQuery = connection->query(DELETE_BY_RUNTIME_ID)
         .withInput(runtimeIdStr, COL_RUNTIME_ID);

      error = connection->execute(deleteQuery);
      if (error)
      {
         return error;
      }

      if (deleteQuery.getAffectedRows() == 0)
      {
         Error error = systemError(boost::system::errc::no_such_file_or_directory,
                           "Runtime with ID " + runtimeIdStr + " not found",
                           ERROR_LOCATION);
         error.addProperty("code", "no_such_file_or_directory");
         return error;
      }

      transaction.commit();
      return Success();
   }

   Error deleteRuntimes(
      const std::string& clusterName,
      const boost::optional<std::string>& resourceId) override
   {
      const auto connection = connectionProvider_();
      if (!connection)
      {
         return systemError(boost::system::errc::resource_unavailable_try_again,
                           "Failed to get database connection",
                           ERROR_LOCATION);
      }

      Transaction transaction(connection);
      Error error;

      std::string deleteSql;
      if (resourceId)
         deleteSql = DELETE_BY_CLUSTER_WITH_RESOURCE_ID;
      else
         deleteSql = DELETE_BY_CLUSTER;

      Query deleteQuery = connection->query(deleteSql)
         .withInput(clusterName, COL_CLUSTER_NAME);

      if (resourceId)
         deleteQuery.withInput(resourceId.get(), COL_RESOURCE_ID);   

      error = connection->execute(deleteQuery);
      if (error)
      {
        return error;
      }

      if (deleteQuery.getAffectedRows() == 0)
      {
         Error error = systemError(boost::system::errc::no_such_file_or_directory,
                           "No runtimes found for cluster name '" + clusterName +
                           "' and resource identifier '" + resourceId.get_value_or("") + "'",
                           ERROR_LOCATION);
         error.addProperty("code", "no_such_file_or_directory");
         return error;
      }

      transaction.commit();

      return Success();
   }

   core::Result<std::vector<Runtime>> listRuntimes() override
   {
      const auto connection = connectionProvider_();
      if (!connection)
      {
         return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                                      "Failed to get database connection",
                                      ERROR_LOCATION));
      }

      Error error;
      Query query = connection->query(
         SELECT_ALL_FIELDS + " ORDER BY " +
         COL_CLUSTER_NAME + ", " + COL_RESOURCE_ID + ", " + COL_PATH);

      Rowset rows;
      error = connection->execute(query, rows);
      if (error)
      {
         return Unexpected(systemError(boost::system::errc::io_error,
                                      "Failed to list runtimes",
                                      error, ERROR_LOCATION));
      }

      std::vector<Runtime> results;

      for (RowsetIterator it = rows.begin(); it != rows.end(); ++it)
      {
         core::Result<Runtime> runtimeResult = rowToRuntime(*it);
         if (!runtimeResult)
         {
            return Unexpected(runtimeResult.error());
         }
         results.push_back(runtimeResult.value());
      }

      return results;
   }

   core::Result<std::vector<Runtime>> listRuntimes(
      const std::string& clusterName,
      const boost::optional<std::string>& resourceId) override
   {
     const auto connection = connectionProvider_();
      if (!connection)
      {
         return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                                      "Failed to get database connection",
                                      ERROR_LOCATION));
      }

      std::string selectSql;
      if (resourceId)
         selectSql = SELECT_BY_CLUSTER_WITH_RESOURCE_ID;
      else
         selectSql = SELECT_BY_CLUSTER;

      Error error;
      Query query = connection->query(selectSql)
         .withInput(clusterName, COL_CLUSTER_NAME);

      if (resourceId)
         query.withInput(resourceId.get(), COL_RESOURCE_ID);
         
      Rowset rows;
      error = connection->execute(query, rows);
      if (error)
      {
         return Unexpected(systemError(boost::system::errc::io_error,
                                      "Failed to list runtimes for cluster",
                                      error, ERROR_LOCATION));
      }

      std::vector<Runtime> results;

      for (RowsetIterator it = rows.begin(); it != rows.end(); ++it)
      {
         core::Result<Runtime> runtimeResult = rowToRuntime(*it);
         if (!runtimeResult)
         {
            return Unexpected(runtimeResult.error());
         }

         results.push_back(runtimeResult.value());
      }

      return results;
   }

private:
   boost::function<boost::shared_ptr<core::database::IConnection>()> connectionProvider_;
};

boost::shared_ptr<RuntimeStore> createRuntimeStore(
   boost::function<boost::shared_ptr<core::database::IConnection>()> connectionProvider)
{
   return boost::make_shared<RuntimeStoreImpl>(connectionProvider);
}

} // namespace runtimes
} // namespace server
} // namespace rstudio