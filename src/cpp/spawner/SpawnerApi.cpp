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

using namespace rstudio::core;
using namespace rstudio::core::http;

// job endpoints
void createJob_v1(const std::string& user, boost::shared_ptr<AsyncConnection> pConnection)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("createJob");
}

void getJobs_v1(const std::string& user, boost::shared_ptr<AsyncConnection> pConnection)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("getJobs");
}

void getJobStatuses_v1(const std::string& user, boost::shared_ptr<AsyncConnection> pConnection)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("getJobStatuses");
}

void getJob_v1(const std::string& user, boost::shared_ptr<AsyncConnection> pConnection,
               const PathParams& params)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("getJob");
}

void getJobStatus_v1(const std::string& user, boost::shared_ptr<core::http::AsyncConnection> pConnection,
                     const PathParams& params)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("getJobStatus");
}

void controlJob_v1(const std::string& user, boost::shared_ptr<AsyncConnection> pConnection,
                   const PathParams& params)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("controlJob");
}

void getJobOutput_v1(const std::string& user, boost::shared_ptr<AsyncConnection> pConnection,
                     const PathParams& params)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("getJobOutput");
}

void getJobResourceUtilization_v1(const std::string& user,
      boost::shared_ptr<AsyncConnection> pConnection, const PathParams& params)
{
   pConnection->response().setStatusCode(core::http::status::Ok);
   pConnection->writeResponse("getJobResourceUtilization");
}

// cluster endpoints
void getClusters_v1(const std::string& user, boost::shared_ptr<AsyncConnection> pConnection)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("getClusters");
}

// misc endpoints
void getInfo_v1(const std::string& user, boost::shared_ptr<AsyncConnection> pConnection)
{
   pConnection->response().setStatusCode(status::Ok);
   pConnection->writeResponse("getInfo");
}

} // namespace api
} // namespace spawner
} // namespace rstudio

