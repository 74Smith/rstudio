/*
 * AuditedJobsRpc.hpp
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

#ifndef AUDITED_JOBS_RPC_HPP
#define AUDITED_JOBS_RPC_HPP

#include <string>

#include <shared_core/Error.hpp>
#include <core/http/AsyncConnection.hpp>

#include "AuditedJobStore.hpp"

namespace rstudio {
namespace server {
namespace audited_jobs {

/**
 * @brief Handles the request to retrieve completed audited jobs for a specific user.
 * 
 * @param username The username of the user whose completed audited jobs are being requested.
 * @param pConnection A pointer to the connection used for the request.
 * @param store The store used to retrieve the audited jobs.
 * 
 * This function is a handler for a JSON-RPC request to the server to retrieve
 * completed audited jobs for a specific user. It supports pagination.
 * 
 * The request should be of the form:
 * 
 * {
 *   "method": "get_completed_audited_jobs",
 *   "params": [
 *     {
 *       "offset": int (optional, defaults to 0),
 *       "limit": int (optional, defaults to 10)
 *     }
 *   ]
 * }
 * 
 */
void getCompletedAuditedJobsHandler(const std::string& username,
                                    boost::shared_ptr<core::http::AsyncConnection> pConnection,
                                    IAuditedJobStore& store);

/**
 * @brief Gets completed audited jobs for a given userId. Added for ease of testing.
 */
void getCompletedAuditedJobsForUserId(const int userId,
                                      const std::string& username,
                                      boost::shared_ptr<core::http::AsyncConnection> pConnection,
                                      IAuditedJobStore& store);

} // namespace audited_jobs
} // namespace server
} // namespace rstudio

#endif // AUDITED_JOBS_RPC_HPP
