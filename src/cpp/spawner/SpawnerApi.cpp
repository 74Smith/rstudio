/*
 * SpawnerApi.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <spawner/SpawnerApi.hpp>

namespace rstudio {
namespace spawner {
namespace api {

// job endpoints
void createJob_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   pConnection->response().setError(core::http::status::Unauthorized, "createJob");
   pConnection->writeResponse();
}

void getJobs_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   pConnection->response().setError(core::http::status::Unauthorized, "getJobs");
   pConnection->writeResponse();
}

void getJobStatuses_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   pConnection->response().setError(core::http::status::Unauthorized, "getJobStatuses");
   pConnection->writeResponse();
}

void getJob_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection, const PathParams& params)
{
   pConnection->response().setError(core::http::status::Unauthorized, "getJob");
   pConnection->writeResponse();
}

void getJobStatus_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection, const PathParams& params)
{
   pConnection->response().setError(core::http::status::Unauthorized, "getJobStatus");
   pConnection->writeResponse();
}

void controlJob_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection, const PathParams& params)
{
   pConnection->response().setError(core::http::status::Unauthorized, "controlJob");
   pConnection->writeResponse();
}

void getJobOutput_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection, const PathParams& params)
{
   pConnection->response().setError(core::http::status::Unauthorized, "getJobOutput");
   pConnection->writeResponse();
}

void getJobResourceUtilization_v1(
      boost::shared_ptr<core::http::AsyncConnection> pConnection, const PathParams& params)
{
   pConnection->response().setError(core::http::status::Unauthorized, "getJobResourceUtilization");
   pConnection->writeResponse();
}

// cluster endpoints
void getClusters_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   pConnection->response().setError(core::http::status::Unauthorized, "getClusters");
   pConnection->writeResponse();
}

// misc endpoints
void getInfo_v1(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   pConnection->response().setError(core::http::status::Unauthorized, "getInfo");
   pConnection->writeResponse();
}

} // namespace api
} // namespace spawner
} // namespace rstudio

