/*
 * RuntimeStore.hpp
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
#ifndef RUNTIME_STORE_HPP
#define RUNTIME_STORE_HPP

#include <string>
#include <ctime>
#include <vector>

#include <core/Result.hpp>
#include <core/Database.hpp>
#include "Runtime.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace runtimes {

class IRuntimeStore
{
 public:
   virtual ~IRuntimeStore() = default;

   /**
    * @brief Creates or updates multiple runtimes in the database.
    * @param runtimeCreates The information about the runtimes to create or update
    *
    * @return A Result containing the vector of created or updated runtimes.
   */
   virtual core::Result<std::vector<Runtime>> createRuntimes(const std::vector<RuntimeCreate>& runtimeCreates) = 0;

   /**
    * @brief Deletes a runtime from the database.
    *
    * @param runtime_id The id of the runtime to delete (UUID string)
    *
    * @return An Error if the runtime could not be deleted
   */
   virtual Error deleteRuntime(const std::string& runtime_id) = 0;
 
   /**
    * @brief Deletes all runtimes matching the given cluster information.
    *
    * @param clusterName The name of the cluster the runtimes are on
    * @param resourceId The resource identifier of the cluster the runtimes are on
    *
    * @return An Error if the runtimes could not be deleted
    */
   virtual Error deleteRuntimes(
      const std::string& clusterName,
      const boost::optional<std::string>& resourceId
   ) = 0;

   /**
    * @brief Lists all runtimes in the database.
    *
    * @return A Result containing a vector of all runtimes.
   */
   virtual core::Result<std::vector<Runtime>> listRuntimes() = 0;

   /**
    * @brief Lists all runtimes matching the given cluster information.
    *
    * @param clusterName The name of the cluster
    * @param resourceId The resource identifier of the cluster
    *
    * @return A Result containing a vector of matching runtimes
    */
   virtual core::Result<std::vector<Runtime>> listRuntimes(
      const std::string& clusterName,
      const boost::optional<std::string>& resourceId) = 0;
};

class RuntimeStore : public IRuntimeStore
{
 public:
   virtual ~RuntimeStore() = default;

   /**
    * @brief Creates or updates multiple runtimes in the database.
    * @param runtimeCreates The information about the runtimes to create or update
    *
    * @return A Result containing the vector of created or updated runtimes.
   */
   virtual core::Result<std::vector<Runtime>> createRuntimes(const std::vector<RuntimeCreate>& runtimeCreates) = 0;

   /**
    * @brief Deletes a runtime from the database.
    *
    * @param runtime_id The id of the runtime to delete (UUID string)
    *
    * @return An Error if the runtime could not be deleted
   */
   virtual Error deleteRuntime(const std::string& runtime_id) = 0;
 
   /**
    * @brief Deletes all runtimes matching the given cluster information.
    *
    * @param clusterName The name of the cluster the runtimes are on
    * @param resourceId The resource identifier of the cluster the runtimes are on
    *
    * @return An Error if the runtimes could not be deleted
    */
   virtual Error deleteRuntimes(
      const std::string& clusterName,
      const boost::optional<std::string>& resourceId
   ) = 0;

   /**
    * @brief Lists all runtimes in the database.
    *
    * @return A Result containing a vector of all runtimes.
   */
   virtual core::Result<std::vector<Runtime>> listRuntimes() = 0;

   /**
    * @brief Lists all runtimes matching the given cluster information.
    *
    * @param clusterName The name of the cluster
    * @param resourceId The resource identifier of the cluster
    *
    * @return A Result containing a vector of matching runtimes
    */
   virtual core::Result<std::vector<Runtime>> listRuntimes(
      const std::string& clusterName,
      const boost::optional<std::string>& resourceId) = 0;
};

// Factory function to create the RuntimeStore implementation
boost::shared_ptr<RuntimeStore> createRuntimeStore(
   boost::function<boost::shared_ptr<core::database::IConnection>()> connectionProvider);

/**
 * @brief Retrieves the runtime store singleton instance.
 */
RuntimeStore& runtimeStore();

} // namespace runtimes
} // namespace server
} // namespace rstudio

#endif // RUNTIME_STORE_HPP