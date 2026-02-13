/*
 * WorkbenchApi.hpp
 *
 * Copyright (C) 2024 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef WORKBENCH_API
#define WORKBENCH_API

#include <core/http/AsyncConnection.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/json/JsonRpc.hpp>

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace api {

const std::string kMethodGetHistoricalSession = "get_historical_session";
const std::string kMethodGetSession = "get_session";
const std::string kMethodLaunchSession = "launch_session";
const std::string kMethodLaunchJob = "launch_job";
const std::string kMethodLaunchAuditedJob = "launch_audited_job";
const std::string kMethodStopSession = "stop_session";
const std::string kMethodStopJob = "stop_job";
const std::string kMethodStopAuditedJob = "stop_audited_job";
const std::string kMethodGetJobOutput = "get_job_output";
const std::string kMethodGetAuditedJobOutput = "get_audited_job_output";
const std::string kMethodGetAuditedJobDetails = "get_audited_job_details";
const std::string kMethodVersion = "version";
const std::string kMethodGetComputeEnvs = "get_compute_envs";
const std::string kMethodGetUsers = "get_users";
const std::string kMethodResumeSession = "resume_session";
const std::string kMethodCloseProject = "close_project";
const std::string kApiPrefix = "/api/";

core::Error initialize();

void sendRequestToWorkspaces(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                             const std::string& methodName,
                             const std::string& username,
                             const core::json::Object& forwardParams,
                             core::http::ResponseHandler responseHandler,
                             core::http::ErrorHandler errorHandler);

void sendJsonPostRequestToWorkspaces(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                                  const std::string& uri,
                                  const std::string& username,
                                  const core::json::Object& forwardParams,
                                  core::http::ResponseHandler responseHandler,
                                  core::http::ErrorHandler errorHandler);

void sendGetRequestToWorkspaces(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                                const std::string& uri,
                                const std::string& username,
                                core::http::ResponseHandler responseHandler,
                                core::http::ErrorHandler errorHandler);

bool validateRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                     const std::string& username,
                     auth::api::Permission permission,
                     auth::api::AccessLevel accessLevel,
                     bool impersonate,
                     bool allowAuthCookie,
                     bool requireUser,
                     std::string* pAuthUser);


void handleGetComputeEnvsRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);
void handleLaunchSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);
void handleLaunchJobRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);
void handleLaunchAuditedJobRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);
void handleStopSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);
void handleStopJobRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);
void handleStopAuditedJobRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);
void handleGetJobOutputRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection);
void handleGetAuditedJobOutputRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection);
void handleGetAuditedJobDetailsRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection);
void handleGetUsersRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection);
void handleResumeSessionRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection);
void handleCloseProjectRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

void handleWorkspacesModelRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, const std::string& username);

core::Error getJsonString(const core::json::Object &obj, const std::string& key, bool optional, std::string* pRes);

void writeErrorResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, const core::Error& error);

core::json::Object getVersionJson();

/*
 * Converts a job which is provided by an end user to use pwb-supervisor. Ths involves a number
 * changes to the job, including:
 * - Adding a launch profile to stdin which is passed to pwb-supervisor.
 * - Changing the exe + args of the job to run pwb-supervisor instead of what was passed in.
 *
 * @param job The job to convert.
 * @param requestUser The user making the request.
 * @param isAudited Whether the job is an audited job.
 *
 * @return The converted job.
 */
core::Result<core::json::Object> convertJobToPwbSupervisor(const core::json::Object& job, const std::string& requestUser, bool isAudited = false);

std::string rootPrefixFromUrl(const std::string& urlStr);

void initializeUserModel(boost::asio::io_context& ioContext);

void handleUserJobStatusEvent(const std::string& username);

} // namespace api
} // namespace server
} // namespace rstudio

#endif
