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

#include <boost/date_time.hpp>
#include <boost/foreach.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/Crypto.hpp>

#include <spawner/plugins/PluginManager.hpp>
#include <spawner/plugins/PluginRequest.hpp>
#include <spawner/plugins/PluginResponse.hpp>
#include <spawner/SpawnerServer.hpp>
#include <spawner/SpawnerVersion.hpp>
#include <spawner/Routing.hpp>
#include <spawner/Util.hpp>

#include <spawner/SpawnerApi.hpp>

namespace rstudio {
namespace spawner {
namespace api {

using namespace rstudio::core;
using namespace rstudio::core::http;
using namespace rstudio::spawner::plugins;

void writeJsonResponse(const json::Value& json,
                       const boost::shared_ptr<ConnectionContext>& pContext,
                       int httpStatus = http::status::Ok)
{
   const boost::shared_ptr<AsyncConnection>& connection = pContext->connection();
   Response& response = connection->response();

   response.setNoCacheHeaders();
   if (response.contentType().empty())
       response.setContentType("application/json") ;

   // set body
   std::stringstream responseStream;
   json::write(json, responseStream);
   Error error = response.setBody(responseStream);

   // report error to client if one occurred
   if (error)
   {
      LOG_ERROR(error);
      response.setError(http::status::InternalServerError,
                        error.code().message());
   }
   else
      response.setStatusCode(httpStatus);

   // log the response
   util::debugLog(pContext, [&]
   {
      return "Writing response: Status: " +
            safe_convert::numberToString(response.statusCode()) +
            ", Body: " + response.body();
   });

   connection->writeResponse();
}

void writeErrorResponse(const ApiError& error,
                        const boost::shared_ptr<ConnectionContext>& pContext)
{
   // serialize the error
   json::Object response;
   response["errorCode"] = error.errorCode;
   response["message"] = error.message;

   writeJsonResponse(response, pContext, error.httpStatus);
}

namespace v1 {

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

// job endpoints
void createJob(boost::shared_ptr<ConnectionContext> pContext)
{
   const boost::shared_ptr<http::AsyncConnection>& connection = pContext->connection();
   const http::Request& request = connection->request();
   const std::string& body = request.body();

   json::Value val;
   if (!json::parse(body, &val) || (val.type() != json::ObjectType))
   {
      writeErrorResponse(ApiError(status::BadRequest, status::BadRequest, "Invalid json object"),
                         pContext);
      return;
   }

   json::Object& job = val.get_obj();

   std::string cluster;
   Error error = json::readObject(job, "cluster", &cluster);

   if (error || cluster.empty())
   {
      writeErrorResponse(ApiError(status::BadRequest, status::BadRequest,
                                  "Job object missing property 'cluster'"), pContext);
      return;
   }

   SubmitJobRequest jobRequest(pContext->id(), pContext->user(), job);

   // create response callback
   JobStateResponseHandler onResponse = [=](const boost::shared_ptr<JobStateResponse>& update)
   {
      writeJsonResponse(update->data, pContext);
   };

   // create error callback
   ErrorResponseHandler onError = [=](const boost::shared_ptr<ErrorResponse>& error)
   {
      writeErrorResponse(ApiError(http::status::InternalServerError, static_cast<int>(error->errorCode),
                                  error->errorMessage), pContext);
   };

   error = pluginManager()->sendRequest(cluster, jobRequest, onResponse, onError);
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }
}

void getJobs(boost::shared_ptr<ConnectionContext> pContext)
{
   // request to get all jobs (*)
   JobStateRequest jobRequest(pContext->id(), pContext->user(), "*");

   // create response callback
   JobStateResponseHandler onResponse = [=](const boost::shared_ptr<JobStateResponse>& update)
   {
      // called
      writeJsonResponse(update->data, pContext);
   };

   // create error callback
   ErrorResponseHandler onError = [=](const boost::shared_ptr<ErrorResponse>& error)
   {
      writeErrorResponse(ApiError(http::status::InternalServerError, static_cast<int>(error->errorCode),
                                  error->errorMessage), pContext);
   };

   // send request to all clusters (*)
   Error error = pluginManager()->sendRequest("*", jobRequest, onResponse, onError);
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }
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
   json::Array infosArray;
   const std::vector<boost::shared_ptr<ClusterInfoResponse> >& infos = pluginManager()->getClusterInfos();
   BOOST_FOREACH(const boost::shared_ptr<ClusterInfoResponse>& info, infos)
   {
      infosArray.push_back(info->data);
   }

   writeJsonResponse(infosArray, pContext);
}

// misc endpoints
void getInfo(boost::shared_ptr<ConnectionContext> pContext)
{
   json::Object responseObj;

   boost::posix_time::time_duration runTime =
         spawner::server().startTime() - boost::posix_time::second_clock::universal_time();

   // get version
   json::Object versionObj;
   versionObj["major"] = spawner::version::versionMajor;
   versionObj["minor"] = spawner::version::versionMinor;
   responseObj["version"] = versionObj;

   // get server metrics
   responseObj["runTime"] = boost::posix_time::to_simple_string(runTime);
   responseObj["totalRequests"] = static_cast<boost::uint64_t>(spawner::server().totalRequests());
   responseObj["connectionCount"] = static_cast<boost::uint64_t>(spawner::server().connectionCount());

   // get cluster infos
   json::Array infosArray;
   const std::vector<boost::shared_ptr<ClusterInfoResponse> >& infos = pluginManager()->getClusterInfos();
   BOOST_FOREACH(const boost::shared_ptr<ClusterInfoResponse>& info, infos)
   {
      infosArray.push_back(info->data);
   }
   responseObj["clusters"] = infosArray;

   writeJsonResponse(responseObj, pContext);
}

} // namespace v1
} // namespace api
} // namespace spawner
} // namespace rstudio

