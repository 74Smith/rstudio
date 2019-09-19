/*
 * LauncherApi.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#include <launcher/LauncherApi.hpp>

#include <boost/algorithm/string.hpp>
#include <boost/date_time.hpp>
#include <boost/foreach.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/Crypto.hpp>
#include <core/Thread.hpp>

#include <launcher/plugins/PluginManager.hpp>
#include <launcher/plugins/PluginRequest.hpp>
#include <launcher/plugins/PluginResponse.hpp>
#include <launcher/LauncherServer.hpp>
#include <launcher/LauncherVersion.hpp>
#include <launcher/Routing.hpp>
#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace api {

using namespace rstudio::core;
using namespace rstudio::core::http;
using namespace rstudio::job_launcher::plugins;

void writeJsonResponse(const json::Value& json,
                       const boost::shared_ptr<RoutingConnectionContext>& pContext,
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
                        const boost::shared_ptr<RoutingConnectionContext>& pContext)
{
   // serialize the error
   json::Object response;
   response["errorCode"] = error.errorCode;
   response["message"] = error.message;

   writeJsonResponse(response, pContext, error.httpStatus);
}

json::Object& scrubResponseObject(json::Object& response)
{
   response.erase("requestId");
   response.erase("responseId");
   response.erase("messageType");
   response.erase("sequences");
   response.erase("seqId");
   response.erase("complete");
   return response;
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

   // change the base-64 character '/'
   // to something that is URL friendly
   boost::replace_all(*pEncoded, "/", "-");

   return true;
}

bool decodeJobId(const std::string& jobId, std::string* pCluster, std::string* pRealId)
{
   // convert any occurrences of - to / since to reverse the construction of the original encoding
   // the - character is used instead of / to make it usable in URLs
   std::string jobIdCopy = jobId;
   boost::replace_all(jobIdCopy, "-", "/");

   // base-64 decode the job ID
   std::vector<unsigned char> decoded;
   Error error = core::system::crypto::base64Decode(jobIdCopy, &decoded);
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

bool replaceJobIdWithEncoded(const std::string& cluster, json::Object* pObj)
{
   std::string jobId;
   Error error = json::readObject(*pObj, "id", &jobId);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   std::string encodedJobId;
   if (!encodeJobId(cluster, jobId, &encodedJobId))
      return false;

   (*pObj)["id"] = json::Value(encodedJobId);
   return true;
}

void stampClusterOnJob(const std::string& cluster, json::Object* pObj)
{
   (*pObj)["cluster"] = cluster;
}

bool getJobIdAndClusterFromPathParams(const PathParams& params,
                                      const boost::shared_ptr<RoutingConnectionContext> pContext,
                                      std::string* pOutCluster, std::string* pOutId)
{
   // get job id from path
   std::string jobId = params.getParam("jobId");
   if (jobId.empty())
   {
      writeErrorResponse(ApiError(status::BadRequest, status::BadRequest,
                                  "Invalid Job ID - must not be empty"), pContext);
      return false;
   }

   // decode job id into its cluster and cluster-specific job id
   if (!decodeJobId(jobId, pOutCluster, pOutId))
   {
      writeErrorResponse(ApiError(status::BadRequest, status::BadRequest,
                                  "Invalid Job ID - malformed"), pContext);
      return false;
   }

   return true;
}

int errorCodeToHttpStatus(int errorCode)
{
   switch (errorCode)
   {
      case ResponseError::InvalidResponse:
      case ResponseError::UnknownError:
      case ResponseError::JobControlFailure:
         return http::status::InternalServerError;
      case ResponseError::RequestNotSupported:
         return http::status::NotImplemented;
      case ResponseError::JobNotFound:
      case ResponseError::JobOutputNotFound:
         return http::status::NotFound;
      case ResponseError::InvalidRequest:
         return http::status::BadRequest;
      case ResponseError::PluginRestarted:
      case ResponseError::Timeout:
         return http::status::ServiceUnavailable;
      case ResponseError::JobNotRunning:
      case ResponseError::InvalidJobState:
         return http::status::Conflict;
      default:
         return http::status::InternalServerError;
   }
}

void errorCallback(const boost::shared_ptr<ErrorResponse>& error,
                   boost::shared_ptr<RoutingConnectionContext> pContext)
{
   int statusCode = errorCodeToHttpStatus(error->errorCode);
   writeErrorResponse(ApiError(statusCode, static_cast<int>(error->errorCode),
                               error->errorMessage), pContext);
}

void connectionClosedCallback(boost::shared_ptr<RoutingConnectionContext> pContext,
                              StreamCancellationHandle cancelHandle)
{
   util::debugLog(pContext, [] {return "Streaming connection closed";});
   cancelHandle.reset();
}

// job endpoints
void createJob(boost::shared_ptr<RoutingConnectionContext> pContext)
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

   // read job object from body
   const json::Object& job = val.get_obj();

   std::string cluster;
   Error error = json::readObject(job, "cluster", &cluster);

   if (error || cluster.empty())
   {
      writeErrorResponse(ApiError(status::BadRequest, status::BadRequest,
                                  "Job object missing property 'cluster'"), pContext);
      return;
   }

   // create response callback
   JobStateResponseHandler onResponse = [=](const boost::shared_ptr<JobStateResponse>& update)
   {
      BOOST_FOREACH(json::Value val, update->jobsJson)
      {
         // return the first job in the array
         // currently this endpoint only supports submitting one job,
         // so that means the only job to be returned would be that which was submitted
         json::Object obj = val.get_obj();
         if (!replaceJobIdWithEncoded(update->cluster, &obj))
            LOG_ERROR_MESSAGE("Could not replace Job id from JobStateResponse: " + json::write(val));

         stampClusterOnJob(update->cluster, &obj);
         writeJsonResponse(scrubResponseObject(obj), pContext);
         return;
      }
   };

   SubmitJobRequest jobRequest(pContext->id(),
                               pContext->user().realUser(),
                               pContext->user().effectiveUser(),
                               job);

   error = pluginManager()->sendRequest(cluster, jobRequest, onResponse,
                                        boost::bind(errorCallback, _1, pContext));
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }
}

void getJobs(boost::shared_ptr<RoutingConnectionContext> pContext)
{
   const Request& request = pContext->connection()->request();

   boost::optional<std::string> startTimeOption;
   boost::optional<std::string> endTimeOption;
   boost::optional<std::set<std::string> > fields;
   boost::optional<std::vector<std::string> > tags;
   boost::optional<std::vector<std::string> > statuses;

   // get query params (if specified)
   std::string startTime = request.queryParamValue("startTime");
   std::string endTime = request.queryParamValue("endTime");
   std::string statusFilter = request.queryParamValue("status");

   std::string fieldsStr = request.queryParamValue("fields");
   if (!fieldsStr.empty())
   {
      // parse fields separated by a ','
      fields = std::set<std::string>();
      boost::algorithm::split(fields.get(), fieldsStr, boost::is_any_of(","));
   }

   if (!startTime.empty())
      startTimeOption = startTime;
   if (!endTime.empty())
      endTimeOption = endTime;

   for (const Field& field : request.queryParams())
   {
      if (field.first == "tag")
      {
         if (!tags)
            tags = std::vector<std::string>();

         tags->push_back(field.second);
      }
   }

   // parse status filter (multiple statuses can be separated by |)
   if (!statusFilter.empty())
   {
      std::vector<std::string> statusCollection;
      boost::algorithm::split(statusCollection, statusFilter, boost::is_any_of("|"));
      statuses = statusCollection;
   }

   // create a json array buffer to store responses as they come in
   // we do this "buffering" because we could potentially be waiting on responses
   // from multiple different clusters
   boost::shared_ptr<json::Array> buffer = boost::make_shared<json::Array>();

   // create mutex to synchronize access to the buffer - callbacks are multithreaded so we need
   // to ensure that access to the buffer is synchronized to prevent data corruption
   boost::shared_ptr<boost::mutex> mutex = boost::make_shared<boost::mutex>();

   // create response callback
   JobStateResponseHandler onResponse = [=](const boost::shared_ptr<JobStateResponse>& update)
   {
      for (const json::Value& val : update->jobsJson)
      {
         json::Object obj = val.get_obj();

         // overwrite the job id with our encoded version
         scrubResponseObject(obj);
         if (!replaceJobIdWithEncoded(update->cluster, &obj))
            LOG_ERROR_MESSAGE("Could not replace Job id from JobStateResponse: " + json::write(val));

         stampClusterOnJob(update->cluster, &obj);

         // append data to buffer
         LOCK_MUTEX(*mutex)
         {
            buffer->push_back(val);
         }
         END_LOCK_MUTEX
      }
   };

   OnCompleteHandler onComplete = [=]()
   {
      LOCK_MUTEX(*mutex)
      {
         // write out the entire json buffer (array of jobs)
         writeJsonResponse(*buffer.get(), pContext);
      }
      END_LOCK_MUTEX
   };

   // send request to all clusters (*) and get all jobs (*)
   JobStateRequest jobRequest(pContext->id(),
                              pContext->user().realUser(),
                              pContext->user().effectiveUser(),
                              "*",
                              "*",
                              fields,
                              tags,
                              startTimeOption,
                              endTimeOption,
                              statuses);

   Error error = pluginManager()->sendRequest("*", jobRequest, onResponse,
                                              boost::bind(errorCallback, _1, pContext), onComplete);
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }
}

void getJobStatuses(boost::shared_ptr<RoutingConnectionContext> pContext)
{
   // create response callback
   JobStatusResponseHandler onResponse =
   [=](const boost::shared_ptr<JobStatusResponse>& update)
   {
      // remove sequence data from outgoing client data
      // this information is only used for routing and is irrelevant to clients
      json::Object response = update->data;
      scrubResponseObject(response);

      // replace job id with our internal representation of it
      if (!replaceJobIdWithEncoded(update->cluster, &response))
         LOG_ERROR_MESSAGE("Could not replace Job id from JobStatusResponse: " + json::write(response));

      pContext->writeStreamResponse(response, http::status::Ok);
   };

   OnCompleteHandler onComplete = [=]()
   {
      pContext->endStream();
   };

   // construct request for all jobs (*) with a cancellation handle
   StreamCancellationHandle cancelHandle;
   JobStatusRequest request(pContext->id(),
                            pContext->user().realUser(),
                            pContext->user().effectiveUser(),
                            "*",
                            "*");

   // send request to all clusters (*)
   Error error = pluginManager()->sendRequest("*", request, &cancelHandle, onResponse,
                                              boost::bind(errorCallback, _1, pContext), onComplete);
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }

   // start listening for client disconnects
   // when the client disconnects, the cancellation handle will go out of scope and
   // the stream will be canceled automatically
   pContext->setConnectionClosedCallback(boost::bind(&connectionClosedCallback, pContext, cancelHandle));
}

void getJob(boost::shared_ptr<RoutingConnectionContext> pContext, const PathParams& params)
{
   const Request& request = pContext->connection()->request();

   // get cluster and real job id
   std::string cluster;
   std::string realJobId;
   if (!getJobIdAndClusterFromPathParams(params, pContext, &cluster, &realJobId))
      return;

   // get query params
   boost::optional<std::set<std::string> > fields;
   std::string fieldsStr = request.queryParamValue("fields");
   if (!fieldsStr.empty())
   {
      // parse fields separated by a ','
      fields = std::set<std::string>();
      boost::algorithm::split(fields.get(), fieldsStr, boost::is_any_of(","));
   }

   // create response callback
   JobStateResponseHandler onResponse = [=](const boost::shared_ptr<JobStateResponse>& update)
   {
      for (const json::Value& val : update->jobsJson)
      {
         // return the first job in the array
         // there SHOULD only be one job in the array (since this request was for only one job)
         json::Object obj = val.get_obj();
         scrubResponseObject(obj);
         if (!replaceJobIdWithEncoded(update->cluster, &obj))
            LOG_ERROR_MESSAGE("Could not replace Job id from JobStateResponse: " + json::write(val));

         stampClusterOnJob(update->cluster, &obj);
         writeJsonResponse(obj, pContext);
         return;
      }
   };

   JobStateRequest jobRequest(pContext->id(),
                              pContext->user().realUser(),
                              pContext->user().effectiveUser(),
                              params.getParam("jobId"),
                              realJobId,
                              fields);

   Error error = pluginManager()->sendRequest(cluster, jobRequest, onResponse,
                                              boost::bind(errorCallback, _1, pContext));
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }
}

void getJobStatus(boost::shared_ptr<RoutingConnectionContext> pContext, const PathParams& params)
{
   // get cluster and real job ids
   std::string cluster;
   std::string realJobId;
   if (!getJobIdAndClusterFromPathParams(params, pContext, &cluster, &realJobId))
      return;

   // create response callback
   JobStatusResponseHandler onResponse =
   [=](const boost::shared_ptr<JobStatusResponse>& update)
   {
      // remove sequence data from outgoing client data
      // this information is only used for routing and is irrelevant to clients
      json::Object response = update->data;
      scrubResponseObject(response);

      // replace job id with our internal representation of it
      if (!replaceJobIdWithEncoded(update->cluster, &response))
         LOG_ERROR_MESSAGE("Could not replace Job id from JobStatusResponse: " + json::write(update->data));

      pContext->writeStreamResponse(response, http::status::Ok);
   };

   OnCompleteHandler onComplete = [=]()
   {
      pContext->endStream();
   };

   // construct request with a cancellation handle
   StreamCancellationHandle cancelHandle;
   JobStatusRequest request(pContext->id(),
                            pContext->user().realUser(),
                            pContext->user().effectiveUser(),
                            params.getParam("jobId"),
                            realJobId);

   // send request
   Error error = pluginManager()->sendRequest(cluster, request, &cancelHandle, onResponse,
                                              boost::bind(errorCallback, _1, pContext), onComplete);
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }

   // start listening for client disconnects
   // when the client disconnects, the cancellation handle will go out of scope and
   // the stream will be canceled automatically
   pContext->setConnectionClosedCallback(boost::bind(&connectionClosedCallback, pContext, cancelHandle));
}

void controlJob(boost::shared_ptr<RoutingConnectionContext> pContext, const PathParams& params)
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

   // get job control object from request body
   const json::Object& payload = val.get_obj();

   std::string op;
   Error error = json::readObject(payload, "operation", &op);

   if (error || op.empty())
   {
      writeErrorResponse(ApiError(status::BadRequest, status::BadRequest,
                                  "Body missing property 'operation'"), pContext);
      return;
   }

   // lowercase the operation string
   std::transform(op.begin(), op.end(), op.begin(), ::tolower);

   int jobOperation;
   if (!JobOperation::fromString(op, &jobOperation))
   {
      writeErrorResponse(ApiError(status::BadRequest, status::BadRequest,
                                  "Invalid value for property 'operation'"), pContext);
      return;
   }

   // get cluster and real job ids
   std::string cluster;
   std::string realJobId;
   if (!getJobIdAndClusterFromPathParams(params, pContext, &cluster, &realJobId))
      return;

   // create response callback
   JobControlResponseHandler onResponse = [=](const boost::shared_ptr<JobControlResponse>& update)
   {
      writeJsonResponse(scrubResponseObject(update->data), pContext);
   };

   JobControlRequest jobRequest(pContext->id(),
                                pContext->user().realUser(),
                                pContext->user().effectiveUser(),
                                params.getParam("jobId"),
                                realJobId,
                                jobOperation);

   error = pluginManager()->sendRequest(cluster, jobRequest, onResponse,
                                        boost::bind(errorCallback, _1, pContext));
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }
}

void getJobOutput(boost::shared_ptr<RoutingConnectionContext> pContext, const PathParams& params)
{
   // get cluster and real job ids
   std::string cluster;
   std::string realJobId;
   if (!getJobIdAndClusterFromPathParams(params, pContext, &cluster, &realJobId))
      return;

   // get query parameters which indicate the type of output to read (if specified)
   std::string outputTypeStr = pContext->connection()->request().queryParamValue("type");
   std::transform(outputTypeStr.begin(), outputTypeStr.end(), outputTypeStr.begin(), ::tolower);
   if (outputTypeStr.empty())
      outputTypeStr = "both";

   int outputType;
   if (!JobOutputType::fromString(outputTypeStr, &outputType))
   {
      // invalid output type specified - send an error
      writeErrorResponse(
               ApiError(http::status::BadRequest, 1,
                        "Invalid query string parameter type: must be one of stdout, stderr, or both"),
                         pContext);
      return;
   }

   // create response callback
   JobOutputResponseHandler onResponse =
   [=](const boost::shared_ptr<JobOutputResponse>& update)
   {
      json::Object responseObject = scrubResponseObject(update->data);
      if (!responseObject.empty())
         pContext->writeStreamResponse(responseObject, http::status::Ok);
   };

   OnCompleteHandler onComplete = [=]()
   {
      pContext->endStream();
   };

   // construct request with a cancellation handle
   StreamCancellationHandle cancelHandle;
   JobOutputRequest request(pContext->id(),
                            pContext->user().realUser(),
                            pContext->user().effectiveUser(),
                            params.getParam("jobId"),
                            realJobId,
                            outputType);

   // send request
   Error error = pluginManager()->sendRequest(cluster, request, &cancelHandle, onResponse,
                                              boost::bind(errorCallback, _1, pContext), onComplete);
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }

   // start listening for client disconnects
   // when the client disconnects, the cancellation handle will go out of scope and
   // the stream will be canceled automatically
   pContext->setConnectionClosedCallback(boost::bind(&connectionClosedCallback, pContext, cancelHandle));
}

void getJobResourceUtilization(boost::shared_ptr<RoutingConnectionContext> pContext, const PathParams& params)
{
   // get cluster and real job ids
   std::string cluster;
   std::string realJobId;
   if (!getJobIdAndClusterFromPathParams(params, pContext, &cluster, &realJobId))
      return;

   // create response callback
   JobResourceUtilizationResponseHandler onResponse =
   [=](const boost::shared_ptr<JobResourceUtilizationResponse>& update)
   {
      json::Object responseObject = scrubResponseObject(update->data);
      if (!responseObject.empty())
         pContext->writeStreamResponse(responseObject, http::status::Ok);
   };

   OnCompleteHandler onComplete = [=]()
   {
      pContext->endStream();
   };

   // construct request with a cancellation handle
   StreamCancellationHandle cancelHandle;
   JobResourceUtilizationRequest request(pContext->id(),
                                         pContext->user().realUser(),
                                         pContext->user().effectiveUser(),
                                         params.getParam("jobId"),
                                         realJobId);

   // send request
   Error error = pluginManager()->sendRequest(cluster, request, &cancelHandle, onResponse,
                                              boost::bind(errorCallback, _1, pContext), onComplete);
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }

   // start listening for client disconnects
   // when the client disconnects, the cancellation handle will go out of scope and
   // the stream will be canceled automatically
   pContext->setConnectionClosedCallback(boost::bind(&connectionClosedCallback, pContext, cancelHandle));
}

void getJobNetwork(boost::shared_ptr<RoutingConnectionContext> pContext, const PathParams& params)
{
   // get cluster and real job ids
   std::string cluster;
   std::string realJobId;
   if (!getJobIdAndClusterFromPathParams(params, pContext, &cluster, &realJobId))
      return;

   // create response callback
   JobNetworkResponseHandler onResponse =
   [=](const boost::shared_ptr<JobNetworkResponse>& response)
   {
      json::Object responseObject = scrubResponseObject(response->data);
      writeJsonResponse(responseObject, pContext);
   };

   // construct request
   JobNetworkRequest request(pContext->id(),
                             pContext->user().realUser(),
                             pContext->user().effectiveUser(),
                             params.getParam("jobId"),
                             realJobId);

   // send request
   Error error = pluginManager()->sendRequest(cluster, request, onResponse,
                                              boost::bind(errorCallback, _1, pContext));
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }
}


// cluster endpoints
void getClustersImpl(boost::shared_ptr<RoutingConnectionContext> pContext,
                     const json::Object& parentObj = json::Object())
{
   // create a json array buffer to store responses as they come in
   // we do this "buffering" because we could potentially be waiting on responses
   // from multiple different clusters
   boost::shared_ptr<json::Array> buffer = boost::make_shared<json::Array>();

   // create a mutex to synchronize access to the buffer - this is necessary
   // because callbacks are multithreaded so we need to ensure thread safety
   // of the buffer to prevent data corruption
   boost::shared_ptr<boost::mutex> mutex = boost::make_shared<boost::mutex>();

   // create response callback
   ClusterInfoResponseHandler onResponse = [=](const boost::shared_ptr<ClusterInfoResponse>& update)
   {
      scrubResponseObject(update->data);

      LOCK_MUTEX(*mutex)
      {
         // append data to buffer
         buffer->push_back(update->data);
      }
      END_LOCK_MUTEX
   };

   OnCompleteHandler onComplete = [=]()
   {
      LOCK_MUTEX(*mutex)
      {
         if (parentObj.empty())
         {
            // write out the entire json buffer (array of jobs)
            writeJsonResponse(*buffer.get(), pContext);
         }
         else
         {
            json::Object resultObj = parentObj;
            resultObj["clusters"] = *buffer;
            writeJsonResponse(resultObj, pContext);
         }
      }
      END_LOCK_MUTEX
   };

   // send request to all clusters (*)
   ClusterInfoRequest infoRequest(pContext->id(),
                                  pContext->user().realUser(),
                                  pContext->user().effectiveUser());

   Error error = pluginManager()->sendRequest("*", infoRequest, onResponse,
                                              boost::bind(errorCallback, _1, pContext), onComplete);
   if (error)
   {
      writeErrorResponse(ApiError(error.code().value(), error.code().value(),
                                  error.getProperty("description")), pContext);
      return;
   }
}

void getClusters(boost::shared_ptr<RoutingConnectionContext> pContext)
{
   getClustersImpl(pContext);
}

// misc endpoints
void getStatus(boost::shared_ptr<RoutingConnectionContext> pContext)
{
   json::Object responseObj;

   json::Object metricsJson;
   boost::posix_time::time_duration runTime =
         boost::posix_time::second_clock::universal_time() - job_launcher::server().startTime();
   metricsJson["runTime"] = boost::posix_time::to_simple_string(runTime);
   metricsJson["totalRequests"] = static_cast<boost::uint64_t>(job_launcher::server().totalRequests());
   metricsJson["connectionCount"] = static_cast<boost::uint64_t>(job_launcher::server().connectionCount());

   responseObj["metrics"] = metricsJson;
   responseObj["status"] = pluginManager()->getCurrentStatus().toString();

   writeJsonResponse(responseObj, pContext);
}

void getInfo(boost::shared_ptr<RoutingConnectionContext> pContext)
{
   json::Object responseObj;

   // get version
   json::Object versionObj;
   versionObj["major"] = job_launcher::version::versionMajor;
   versionObj["minor"] = job_launcher::version::versionMinor;
   responseObj["version"] = versionObj;

   // get cluster infos
   getClustersImpl(pContext, responseObj);
}

void getUser(boost::shared_ptr<RoutingConnectionContext> pContext)
{
   json::Object responseObj;
   responseObj["isAdmin"] = pContext->user().effectiveUser() == "*";
   responseObj["username"] = pContext->user().realUser();

   writeJsonResponse(responseObj, pContext);
}

} // namespace v1
} // namespace api
} // namespace job_launcher
} // namespace rstudio

