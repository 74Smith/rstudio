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

#include <core/system/Crypto.hpp>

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

bool encodeJobId(const std::string& cluster, const std::string& jobId, std::string* pEncoded)
{
   // construct the combined job-id string
   std::string id = cluster + ":" + jobId;

   // base-64 encode the id
   std::vector<unsigned char> data;
   std::copy(id.begin(), id.end(), std::back_inserter(data));

   Error error = core::system::crypto::base64Encode(data, pEncoded);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return true;
}

bool decodeJobId(const std::string& jobId, std::string* pCluster, std::string* pRealId)
{
   // base-64 decode the job ID
   std::vector<unsigned char> decoded;
   Error error = core::system::crypto::base64Decode(jobId, &decoded);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // construct a string representation of the decoded data
   std::string decodedJobId(decoded.begin(), decoded.end());

   // parse the decoded job ID into its parts
   size_t loc = decodedJobId.find(':');
   if (loc == std::string::npos)
   {
      LOG_ERROR_MESSAGE("Decoded Job ID is invalid: " + decodedJobId);
      return false;
   }

   *pCluster = decodedJobId.substr(0, loc);
   *pRealId = decodedJobId.substr(loc + 1);
   return true;
}

} // namespace v1
} // namespace api
} // namespace spawner
} // namespace rstudio

