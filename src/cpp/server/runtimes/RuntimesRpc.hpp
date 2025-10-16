/*
 * RuntimesRpc.hpp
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
#ifndef RUNTIMES_RPC_HPP
#define RUNTIMES_RPC_HPP

#include <string>
#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

namespace rstudio {
namespace server {
namespace runtimes {

/**
 * @brief Add multiple runtimes from JSON specification
 *
 * @param runtimesJsonStr JSON string containing runtime specifications array
 * @param pResultJson Object to store the result JSON
 * @return core::Error Error if one occurred
 *
 * This function takes a JSON string representation of an array of runtimes
 * and adds them to the runtime store. It returns the runtime IDs in the result object.
 */
core::Error addRuntimes(const std::string& runtimesJsonStr,
                       core::json::Object* pResultJson);

/**
 * @brief List runtimes with optional cluster filters
 *
 * @param clusterName Optional cluster name to filter by
 * @param resourceId Optional cluster resource ID to filter by
 * @param pResultJson Object to store the result JSON
 * @return core::Error Error if one occurred
 *
 * This function lists runtimes, optionally filtered by cluster information.
 * It returns an array of runtimes in the result object.
 */
core::Error listRuntimes(const std::string& clusterName,
                         const boost::optional<std::string>& resourceId,
                         core::json::Object* pResultJson);

/**
 * @brief Delete a runtime by ID
 *
 * @param runtimeId The ID of the runtime to delete
 * @param pResultJson Object to store the result JSON
 * @return core::Error Error if one occurred
 *
 * This function deletes a runtime by its ID.
 */
core::Error deleteRuntimeById(const std::string& runtimeId,
                              core::json::Object* pResultJson);

/**
 * @brief Delete runtimes by cluster information
 *
 * @param clusterName The cluster name
 * @param clusterResourceId The cluster resource ID
 * @param pResultJson Object to store the result JSON
 * @return core::Error Error if one occurred
 *
 * This function deletes all runtimes matching the given cluster information.
 */
core::Error deleteRuntimesByCluster(const std::string& clusterName,
                                    const boost::optional<std::string>& resourceId,
                                    core::json::Object* pResultJson);

/**
 * @brief Initialize the runtimes subsystem.
 *
 * This initializes the runtime store and registers RPC endpoints
 * for managing runtimes.
 */
core::Error initialize();

} // namespace runtimes
} // namespace server
} // namespace rstudio

#endif // RUNTIMES_RPC_HPP