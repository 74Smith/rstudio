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

namespace v1 {

// job endpoints
void createJob(boost::shared_ptr<ConnectionContext> pContext)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("createJob");
}

void getJobs(boost::shared_ptr<ConnectionContext> pContext)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("getJobs");
}

void getJobStatuses(boost::shared_ptr<ConnectionContext> pContext)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("getJobStatuses");
}

void getJob(boost::shared_ptr<ConnectionContext> pContext, const PathParams& params)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("getJob");
}

void getJobStatus(boost::shared_ptr<ConnectionContext> pContext, const PathParams& params)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("getJobStatus");
}

void controlJob(boost::shared_ptr<ConnectionContext> pContext, const PathParams& params)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("controlJob");
}

void getJobOutput(boost::shared_ptr<ConnectionContext> pContext, const PathParams& params)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("getJobOutput");
}

void getJobResourceUtilization(boost::shared_ptr<ConnectionContext> pContext, const PathParams& params)
{
   pContext->connection()->response().setStatusCode(core::http::status::Ok);
   pContext->connection()->writeResponse("getJobResourceUtilization");
}

// cluster endpoints
void getClusters(boost::shared_ptr<ConnectionContext> pContext)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("getClusters");
}

// misc endpoints
void getInfo(boost::shared_ptr<ConnectionContext> pContext)
{
   pContext->connection()->response().setStatusCode(status::Ok);
   pContext->connection()->writeResponse("getInfo");
}

} // namespace v1
} // namespace api
} // namespace spawner
} // namespace rstudio

