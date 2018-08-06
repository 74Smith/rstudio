/*
 * SpawnerClient.hpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#ifndef SPAWNER_CLIENT_HPP
#define SPAWNER_CLIENT_HPP

#include <boost/algorithm/string.hpp>

#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/FileMode.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/SessionSignature.hpp>

#include <impls/Job.hpp>

#include "SpawnerKey.hpp"

namespace rstudio {
namespace spawner {
namespace client {

using namespace core;
using namespace spawner::impls;

typedef std::pair<std::string, std::string> SessionEndpoint;
typedef std::vector<SessionEndpoint> SessionEndpoints;

typedef boost::function<void(const json::Object&)> GetInfoCompletionHandler;
typedef boost::function<void(const json::Object&)> GetClusterCompletionHandler;
typedef boost::function<void(const std::vector<std::string>&)> GetJobNetworkCompletionHandler;
typedef boost::function<void(const std::string&)> GetSessionPortCompletionHandler;
typedef boost::function<void(const JobPtr&)> GetJobCompletionHandler;
typedef boost::function<void(const std::vector<JobPtr>&)> GetJobsCompletionHandler;
typedef boost::function<void(const SessionEndpoints&)> GetSessionEndpointsCompletionHandler;
typedef boost::function<void(int)> GetSessionExitCodeCompletionHandler;
typedef boost::function<void(bool)> ControlJobCompletionHandler;
typedef boost::function<bool(const std::string&)> OnJobStatusHandler;
typedef boost::function<bool(const json::Object&)> OnJobsStatusHandler;
typedef boost::function<bool(const json::Object&)> OnJobOutputHandler;
typedef boost::function<bool(const json::Object&)> OnJobResourceUtilizationHandler;

static const std::string JobOperationCancel   = "cancel";
static const std::string JobOperationKill     = "kill";
static const std::string JobOperationSuspend  = "suspend";
static const std::string JobOperationStop     = "stop";
static const std::string JobOperationResume   = "resume";

typedef boost::function<void(const core::Error&)> ErrorHandler;

namespace errc {

enum errc_t {
   Success = 0,
   InvalidStatusCode = 1,
   InvalidResponse = 2,
   ObjectNotFound = 3
};

class SpawnerClientErrorCategory : public boost::system::error_category
{
public:
   virtual const char * name() const BOOST_NOEXCEPT
   {
      return "spawner_client";
   }

   virtual std::string message(int ev) const
   {
      switch(ev)
      {
         case errc::Success:
            return "Method call succeeded";

         case errc::InvalidStatusCode:
            return "Spawner service returned invalid status code";

         case errc::InvalidResponse:
            return "Spawner service returned invalid response";

         case errc::ObjectNotFound:
            return "Requested object was not found";

         default:
            BOOST_ASSERT(false);
            return "Unknown error type";
      }
   }
};

} // namespace errc
} // namespace client
} // namespace spawner
} // namespace rstudio

namespace RSTUDIO_BOOST_NAMESPACE {
namespace system {
template <>
struct is_error_code_enum<rstudio::spawner::client::errc::errc_t>
{ static const bool value = true; };
} // namespace system
} // namespace boost

namespace rstudio {
namespace spawner {
namespace client {
namespace errc {

inline boost::system::error_code make_error_code(errc_t e)
{
   return boost::system::error_code(e, SpawnerClientErrorCategory());
}

inline boost::system::error_condition make_error_condition(errc_t e)
{
   return boost::system::error_condition(e, SpawnerClientErrorCategory());
}

} // namespace errc

namespace {

template <typename T>
Error clientError(const T& errc,
                  const std::string& description,
                  const ErrorLocation& loc)
{
   Error error(errc, loc);
   error.addProperty("description", description);
   return error;
}

template <typename T>
Error clientError(const T& errc,
                  const std::string& description,
                  const ErrorLocation& loc,
                  const Error& cause)
{
   Error error(errc, cause, loc);
   error.addProperty("description", description);
   return error;
}

} // anonymous namespace

class SpawnerClient : public boost::enable_shared_from_this<SpawnerClient>
{
public:
   SpawnerClient(boost::asio::io_service& ioService_,
                 const std::string& unixSocketAddress) :
      ioService_(ioService_),
      address_(unixSocketAddress),
      socketType_(UnixSocket),
      portRegex_("port ([\\d]+)")
   {
   }

   SpawnerClient(boost::asio::io_service& ioService_,
                 const std::string& tcpAddress,
                 const std::string& port,
                 bool useSsl) :
      ioService_(ioService_),
      address_(tcpAddress),
      port_(port),
      socketType_(useSsl ? SslSocket : TcpSocket),
      portRegex_("port ([\\d]+)")
   {
   }

   Error initialize()
   {
      // ensure unix socket actually exists
      if (socketType_ == UnixSocket)
      {
         FilePath socketPath(address_);
         if (!socketPath.exists())
            return systemError(boost::system::errc::no_such_file_or_directory, ERROR_LOCATION);
      }

      return Success();
   }

   Error getSessionJob(const std::string& sessionIdentifier,
                       const std::string& username,
                       bool includePending,
                       const GetJobCompletionHandler& onComplete,
                       const ErrorHandler& errorHandler)
   {

      std::vector<std::string> tags { sessionIdentifier };

      std::vector<std::string> statuses {"Running"};
      if (includePending)
         statuses.push_back("Pending");

      return getJobs({}, statuses, tags, username,
       [=](const std::vector<JobPtr>& jobs)
       {
          std::vector<JobPtr> jobCopies = jobs;

          if (jobCopies.size() == 0)
          {
             // no jobs found for the session
             onComplete(JobPtr());
             return;
          }

          // get the latest job
          std::sort(jobCopies.begin(), jobCopies.end(),
           [](const JobPtr& pLeft, const JobPtr& pRight) -> bool
           {
              return pLeft->submissionTime < pRight->submissionTime;
           });

          const JobPtr& pJob = jobCopies.front();
          onComplete(pJob);

        }, errorHandler);
   }

   Error getSessionEndpoints(const std::string& sessionIdentifier,
                             const std::string& containerPort,
                             const std::string& username,
                             const GetSessionEndpointsCompletionHandler& onComplete,
                             const ErrorHandler& errorHandler)
   {
      // get all jobs associated with the session
      SharedThis instance = shared_from_this();

      return getSessionJob(sessionIdentifier, username, false,
       [=](const JobPtr& pJob)
       {
          if (!pJob)
          {
             onComplete(SessionEndpoints());
             return;
          }

          if (pJob->container && !pJob->container.get().image.empty())
          {
             int targetPort = safe_convert::stringTo(containerPort, 0);

             boost::optional<int> publishedPort;
             for (const ExposedPort& port : pJob->exposedPorts)
             {
                if (port.targetPort == targetPort)
                {
                   if (port.publishedPort)
                   {
                      publishedPort = port.publishedPort;
                      break;
                   }
                }
             }

             if (!publishedPort)
             {
                LOG_ERROR_MESSAGE("Job spawner returned no exposed port for session job: " +
                                  sessionIdentifier);
                onComplete(SessionEndpoints());
                return;
             }

             instance->getJobSessionEndpoints(pJob->id,
                                              safe_convert::numberToString(publishedPort.get()),
                                              username,
                                              onComplete,
                                              errorHandler);
          }
          else
          {
             instance->getJobSessionEndpoints(pJob->id, username, onComplete, errorHandler);
          }
       }, errorHandler);
   }

   Error getJobSessionEndpoints(const std::string& jobId,
                                const std::string& username,
                                const GetSessionEndpointsCompletionHandler& onComplete,
                                const ErrorHandler& errorHandler)
   {
      SharedThis instance = shared_from_this();

      return getJobNetwork(jobId, username,
       [=](const std::vector<std::string>& ipAddresses)
       {
          if (ipAddresses.size() == 0)
          {
             LOG_ERROR_MESSAGE("Job spawner returned no IP addresses for job id " + jobId);
             onComplete(SessionEndpoints());
             return;
          }

          // get the port that the session has bound to
          instance->getSessionPort(jobId, username,
           [=](const std::string& port)
           {
              if (port.empty())
              {
                 LOG_ERROR_MESSAGE("Job spawner returned no port for job id " + jobId);
                 onComplete(SessionEndpoints());
                 return;
              }

              SessionEndpoints endpoints;
              for (const std::string& ipAddress : ipAddresses)
              {
                 endpoints.push_back(std::make_pair(ipAddress, port));
              }

              onComplete(endpoints);
          }, errorHandler);
       }, errorHandler);
   }

   Error getJobSessionEndpoints(const std::string& jobId,
                                const std::string& publishedPort,
                                const std::string& username,
                                const GetSessionEndpointsCompletionHandler& onComplete,
                                const ErrorHandler& errorHandler)
   {
      return getJobNetwork(jobId, username,
       [=](const std::vector<std::string>& ipAddresses)
       {
          if (ipAddresses.size() == 0)
          {
             LOG_ERROR_MESSAGE("Job spawner returned no IP addresses for job id " + jobId);
             onComplete(SessionEndpoints());
             return;
          }

          SessionEndpoints endpoints;
          for (const std::string& ipAddress : ipAddresses)
          {
             endpoints.push_back(std::make_pair(ipAddress, publishedPort));
          }

          onComplete(endpoints);
       }, errorHandler);
   }

   Error getInfo(const std::string& username,
                 const GetInfoCompletionHandler& onComplete,
                 const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/info";

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      pClient->execute(boost::bind(&SpawnerClient::handleGetInfoResponse,
                                   shared_from_this(), _1, onComplete, onError),
                       onError);

      return Success();
   }

   Error getCluster(const std::string& cluster,
                    const std::string& username,
                    const GetClusterCompletionHandler& onComplete,
                    const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/clusters";

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      pClient->execute(boost::bind(&SpawnerClient::handleGetClustersResponse,
                                   shared_from_this(), cluster, _1, onComplete, onError),
                       onError);

      return Success();
   }

   Error getJobState(const std::string& jobId,
                     const std::vector<std::string>& fields,
                     const std::string& username,
                     const GetJobCompletionHandler& onComplete,
                     const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/jobs/" + jobId;

      if (!fields.empty())
      {
         std::string fieldsStr = boost::algorithm::join(fields, ",");
         requestUri += "?fields=" + fieldsStr;
      }

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      pClient->execute(boost::bind(&SpawnerClient::handleGetJobResponse,
                                   shared_from_this(), _1, onComplete, onError),
                       onError);

      return Success();
   }

   Error getJobs(const std::vector<std::string>& fields,
                 const std::vector<std::string>& statuses,
                 const std::vector<std::string>& tags,
                 const std::string& username,
                 const GetJobsCompletionHandler& onComplete,
                 const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();
      std::string requestUri = "/v1/jobs?";

      if (!fields.empty())
      {
         std::string fieldsStr = boost::algorithm::join(fields, ",");
         requestUri += "fields=" + fieldsStr;
         requestUri += "&";
      }

      if (!statuses.empty())
      {
         std::string statusesStr = boost::algorithm::join(statuses, "|");
         requestUri += "status=" + statusesStr;
         requestUri += "&";
      }

      for (const std::string& tag : tags)
      {
         requestUri += "tag=" + tag + "&";
      }

      // strip off trailing &
      boost::trim_right_if(requestUri, boost::is_any_of("&"));

      // strip off trailing ? (in case there was no filters)
      boost::trim_right_if(requestUri, boost::is_any_of("?"));

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      pClient->execute(boost::bind(&SpawnerClient::handleGetJobsResponse, shared_from_this(),
                                   _1, onComplete, onError),
                       onError);

      return Success();
   }

   Error getJobsStatus(const std::string& username,
                       const OnJobsStatusHandler& onJobStatus,
                       const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/jobs/status";

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      boost::shared_ptr<std::string> pChunkBuffer = boost::make_shared<std::string>();
      boost::weak_ptr<http::IAsyncClient> pWeakClient = boost::weak_ptr<http::IAsyncClient>(pClient);

      auto cleanup = [=]()
      {
         // free the http client to stop streaming updates
         if (boost::shared_ptr<http::IAsyncClient> pSharedClient = pWeakClient.lock())
         {
            pSharedClient->close();
         }
      };

      pClient->execute(
       [=](const http::Response& response)
       {
          onError(clientError(errc::InvalidResponse,
                              "Jobs status streaming endpoint returned non-stream: "
                                 + response.statusMessage() + ": " + response.body(),
                              ERROR_LOCATION));
       },
       onError,
       [=](const http::Response& response, const std::string& chunk)
       {
          chunkHandler(response, chunk, pChunkBuffer, cleanup, onJobStatus, onError);
       });

      return Success();
   }

   Error getJobStatus(const std::string& jobId,
                      const std::string& username,
                      const OnJobStatusHandler& onJobStatus,
                      const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/jobs/" + jobId + "/status";

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      boost::shared_ptr<std::string> pChunkBuffer = boost::make_shared<std::string>();
      boost::weak_ptr<http::IAsyncClient> pWeakClient = boost::weak_ptr<http::IAsyncClient>(pClient);

      auto cleanup = [=]()
      {
         // free the http client to stop streaming updates
         if (boost::shared_ptr<http::IAsyncClient> pSharedClient = pWeakClient.lock())
         {
            pSharedClient->close();
         }
      };

      auto onData = [=](const json::Object& streamObject) -> bool
      {
         if (streamObject.empty())
         {
            // empty object means the stream has ended - send an
            // empty status to indicate as much to the subscriber
            onJobStatus(std::string());
            return false;
         }

         std::string status;
         Error error = json::readObject(streamObject, "status", &status);
         if (error)
         {
            onError(error);
            return false;
         }

         return onJobStatus(status);
      };

      pClient->execute(
       [=](const http::Response& response)
       {
          onError(clientError(errc::InvalidResponse,
                              "Job status streaming endpoint returned non-stream: "
                                 + response.statusMessage() + ": " + response.body(),
                              ERROR_LOCATION));
       },
       onError,
       [=](const http::Response& response, const std::string& chunk)
       {
          chunkHandler(response, chunk, pChunkBuffer, cleanup, onData, onError);
       });

      return Success();
   }

   void sendRequestToEndpoints(const boost::shared_ptr<SessionEndpoints>& pEndpoints,
                               const boost::shared_ptr<const http::Request>& pRequest,
                               const http::ResponseHandler& onResponse,
                               const ErrorHandler& onError)
   {
      if (pEndpoints->size() == 0)
      {
         onError(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
         return;
      }

      SessionEndpoint endpoint = pEndpoints->back();
      pEndpoints->pop_back();

      // create async client
      boost::shared_ptr<http::IAsyncClient> pClient(
               new http::TcpIpAsyncClient(ioService_, endpoint.first, endpoint.second));

      pClient->request().assign(*pRequest);

      SharedThis instance = shared_from_this();

      pClient->execute(onResponse,
       [=](const Error& error)
       {
          // keep trying all other endpoints
          instance->sendRequestToEndpoints(pEndpoints, pRequest, onResponse, onError);
       });
   }

   Error commandJob(const std::string& jobId,
                    const std::string& username,
                    const std::string& command,
                    const ControlJobCompletionHandler& onComplete,
                    const ErrorHandler& errorHandler)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/jobs/" + jobId + "/control";

      json::Object payload;
      payload["operation"] = command;

      http::Request& req = pClient->request();
      req.setMethod("POST");
      req.setUri(requestUri);
      req.setBody(json::write(payload));
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      pClient->execute(boost::bind(&SpawnerClient::handleControlJobResponse, shared_from_this(),
                                   _1, onComplete),
                       errorHandler);

      return Success();
   }

   Error submitJob(const std::string& username,
                  const impls::Job& job,
                  const GetJobCompletionHandler& onComplete,
                  const ErrorHandler& onError)
   {
      http::ResponseHandler onHttp =
            boost::bind(&SpawnerClient::handleGetJobResponse, shared_from_this(), _1, onComplete, onError);

      return submitJob(username, job, onHttp, onError);
   }

   Error submitJob(const std::string& username,
                  const impls::Job& job,
                  const http::ResponseHandler& onComplete,
                  const ErrorHandler& errorHandler)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      http::Request& req = pClient->request();
      req.setMethod("POST");
      req.setUri("/v1/jobs");
      req.setBody(json::write(job.toJson()));
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      // launch the session
      pClient->execute(onComplete, errorHandler);

      return Success();
   }

   Error getJobOutput(const std::string& jobId,
                      const std::string& username,
                      const OnJobOutputHandler& onOutput,
                      const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/jobs/" + jobId + "/output";

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      // create tracking variables on the heap so they can be accessed from the lambda
      boost::shared_ptr<std::string> pOutput(new std::string());
      boost::weak_ptr<http::IAsyncClient> pWeakClient = boost::weak_ptr<http::IAsyncClient>(pClient);

      // clean up the http client. we use a weak reference here to prevent
      // client callbacks from capturing strong references to itself, thus preventing
      // the memory from being properly freed
      auto cleanup = [=]()
      {
         if (boost::shared_ptr<http::IAsyncClient> pSharedClient = pWeakClient.lock())
         {
            pSharedClient->close();
         }
      };

      pClient->execute(
       [=](const http::Response& response)
       {
          // if this response handler is called, we did not receive a chunked encoding response
          // this means that something went wrong, so log an error
          LOG_ERROR_MESSAGE("Output stream for job " + jobId + " returned non-chunked response: " +
                            response.statusMessage() + ": " + response.body());

          onError(clientError(errc::InvalidResponse,
                              "Job output streaming endpoint returned non-stream: "
                                 + response.statusMessage() + ": " + response.body(),
                              ERROR_LOCATION));
       },
       onError,
       [=](const http::Response& resp, const std::string& chunk) mutable
       {
          chunkHandler(resp, chunk, pOutput, cleanup, onOutput, onError);
       });

      return Success();
   }

   Error getJobResourceUtilization(const std::string& jobId,
                                   const std::string& username,
                                   const OnJobResourceUtilizationHandler& onOutput,
                                   const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/jobs/" + jobId + "/resourceUtilization";

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      boost::shared_ptr<std::string> pOutput(new std::string());
      boost::weak_ptr<http::IAsyncClient> pWeakClient = boost::weak_ptr<http::IAsyncClient>(pClient);

      // clean up the http client. we use a weak reference here to prevent
      // client callbacks from capturing strong references to itself, thus preventing
      // the memory from being properly freed
      auto cleanup = [=]()
      {
         if (boost::shared_ptr<http::IAsyncClient> pSharedClient = pWeakClient.lock())
         {
            pSharedClient->close();
         }
      };

      pClient->execute(
       [=](const http::Response& response)
       {
          // if this response handler is called, we did not receive a chunked encoding response
          // this means that something went wrong, so log an error
          LOG_ERROR_MESSAGE("Output stream for job " + jobId + " returned non-chunked response: " +
                            response.statusMessage() + ": " + response.body());

          onError(clientError(errc::InvalidResponse,
                              "Job resource utilization streaming endpoint returned non-stream: "
                                 + response.statusMessage() + ": " + response.body(),
                              ERROR_LOCATION));
       },
       onError,
       [=](const http::Response& resp, const std::string& chunk) mutable
       {
          chunkHandler(resp, chunk, pOutput, cleanup, onOutput, onError);
       });

      return Success();
   }

private:
   std::string createSpawnerAuthCookie(const std::string& username, const http::Request& request)
   {
      http::Cookie authCookie =
            http::secure_cookie::createSecureCookie("user-id", username, request,
                                                    boost::posix_time::time_duration(1, 0, 0, 0),
                                                    "/", false);

      return authCookie.cookieHeaderValue();
   }

   void chunkHandler(const http::Response& response,
                     const std::string& chunk,
                     boost::shared_ptr<std::string> pChunkBuffer,
                     const boost::function<void(void)>& cleanup,
                     const boost::function<bool(const json::Object&)>& onData,
                     const boost::function<void(const Error&)>& onError)
   {
      if (response.statusCode() != http::status::Ok)
      {
         cleanup();

         onError(clientError(errc::InvalidStatusCode,
                             "Received invalid status code from jobs status stream: " +
                                response.statusMessage(),
                             ERROR_LOCATION));
         return;
      }

      if (chunk.empty())
      {
         cleanup();
         onData(json::Object());
         return;
      }

      // append latest chunk data to chunk buffer
      *pChunkBuffer += chunk;

      // statuses are separated by newlines, so read one status at a time
      while (true)
      {
         size_t pos = pChunkBuffer->find('\n');
         if (pos == std::string::npos)
            break;

         std::string jsonStr = pChunkBuffer->substr(0, pos);
         json::Value value;
         if (!json::parse(jsonStr, &value) || value.type() != json::ObjectType)
         {
            cleanup();

            onError(clientError(errc::InvalidResponse,
                                "Received invalid object from stream: " +
                                   jsonStr,
                                ERROR_LOCATION));
            return;
         }

         const json::Object& jsonObject = value.get_obj();

         *pChunkBuffer = pChunkBuffer->substr(pos + 1);

         bool continueStream = onData(jsonObject);
         if (!continueStream)
         {
            cleanup();
            return;
         }
      }
   }

   void handleGetJobNetworkResponse(const http::Response& response,
                                    const GetJobNetworkCompletionHandler& onComplete,
                                    const ErrorHandler& onError)
   {
      if (response.statusCode() != http::status::Ok)
      {
         Error error = clientError(errc::InvalidStatusCode,
                                   "Spawner job network endpoint returned invalid status: " +
                                      response.statusMessage(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      json::Value val;
      if (!json::parse(response.body(), &val))
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner job network endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      if (val.type() != json::ObjectType)
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner job network endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      const json::Object& responseJson = val.get_obj();

      auto iter = responseJson.find("ipAddresses");
      if (iter == responseJson.end())
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner job network endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      const json::Value& ipVal = iter->second;
      if (ipVal.type() != json::ArrayType)
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner job network endpoint ipAddresses field is not an array: " +
                                      json::write(ipVal),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      std::vector<std::string> ipAddresses;

      const json::Array& ipVals = ipVal.get_array();
      for (const json::Value& ipAddr : ipVals)
      {
         if (ipAddr.type() == json::StringType)
            ipAddresses.push_back(ipAddr.get_str());
      }

      // sort the IP addresses to ensure IPv4 comes first (prefer IPv4)
      std::sort(ipAddresses.begin(), ipAddresses.end(), [](const std::string& ip1, const std::string& ip2)
      {
         boost::system::error_code err;
         boost::asio::ip::address addr = boost::asio::ip::address::from_string(ip1, err);
         if (err)
            return false; // put invalid IPs at the back (shouldn't happen)

         boost::asio::ip::address addr2 = boost::asio::ip::address::from_string(ip2, err);
         if (err)
            return true; // put invalid IPs at the back

         if (addr.is_v4() && addr2.is_v6())
            return true;
         else if (addr.is_v6() && addr.is_v4())
            return false;
         else // they are both ipv4 or ipv6
            return ip1 < ip2;
      });

      onComplete(ipAddresses);
   }

   // gets IP addresses / host info for a running job
   Error getJobNetwork(const std::string& jobId,
                       const std::string& username,
                       const GetJobNetworkCompletionHandler& onComplete,
                       const ErrorHandler& onError)
   {
      boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();

      std::string requestUri = "/v1/jobs/" + jobId + "/network";

      http::Request& req = pClient->request();
      req.setMethod("GET");
      req.setUri(requestUri);
      req.setHeader("Cookie", createSpawnerAuthCookie(username, req));

      Error error = server_core::sessions::signRequest(spawnerKey(), req, false);
      if (error)
         return error;

      pClient->execute(boost::bind(&SpawnerClient::handleGetJobNetworkResponse, shared_from_this(),
                                   _1, onComplete, onError),
                       onError);

      return Success();
   }

   void handleGetInfoResponse(const http::Response& response,
                              const GetInfoCompletionHandler& onComplete,
                              const ErrorHandler& onError)
   {
      if (response.statusCode() != http::status::Ok)
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get info endpoint returned invalid status: " +
                                      response.statusMessage(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      json::Value val;
      if (!json::parse(response.body(), &val))
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get info endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      if (val.type() != json::ObjectType)
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get info endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      onComplete(val.get_obj());
   }

   void handleGetClustersResponse(const std::string& clusterName,
                                  const http::Response& response,
                                  const GetClusterCompletionHandler& onComplete,
                                  const ErrorHandler& onError)
   {
      if (response.statusCode() != http::status::Ok)
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get clusters endpoint returned invalid status: " +
                                      response.statusMessage(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      json::Value clusters;
      if (!json::parse(response.body(), &clusters))
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get clusters endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      if (clusters.type() != json::ArrayType)
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get clusters endpoint returned invalid response: " +
                                      response.statusMessage() + " " + response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      const json::Array& clustersArray = clusters.get_array();

      for (const json::Value& cluster : clustersArray)
      {
         if (cluster.type() != json::ObjectType)
         {
            Error error = clientError(errc::InvalidResponse,
                                      "Spawner get clusters endpoint returned invalid object in array: " +
                                         json::write(cluster),
                                      ERROR_LOCATION);
            onError(error);
            return;
         }

         const json::Object& clusterObj = cluster.get_obj();

         std::string name;
         Error error = json::readObject(clusterObj, "name", &name);
         if (error)
         {
            Error clientErr = clientError(errc::InvalidResponse,
                                          "Spawner get clusters endpoint returned invalid object in array: " +
                                             json::write(cluster),
                                          ERROR_LOCATION,
                                          error);
            onError(clientErr);
            return;
         }

         if (name == clusterName)
         {
            onComplete(clusterObj);
            return;
         }
      }

      // if we got this far, the cluster was not found
      onError(clientError(errc::ObjectNotFound, "Cluster not found", ERROR_LOCATION));
   }

   void handleGetJobResponse(const http::Response& response,
                             const GetJobCompletionHandler& onComplete,
                             const ErrorHandler& onError)
   {
      if (response.statusCode() != http::status::Ok)
      {
         Error error = clientError(errc::InvalidStatusCode,
                                   "Spawner get job endpoint returned invalid status: " +
                                      response.statusMessage(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      json::Value val;
      if (!json::parse(response.body(), &val))
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get job endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      if (val.type() != json::ObjectType)
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get job endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      const json::Object& jobObj = val.get_obj();
      JobPtr job;

      Error error = Job::fromJson(jobObj, &job, false);
      if (error)
      {
         Error clientErr = clientError(errc::InvalidResponse,
                                       "Spawner get job endpoint returned invalid job: " +
                                          response.body(),
                                       ERROR_LOCATION,
                                       error);
         onError(clientErr);
         return;
      }

      onComplete(job);
   }

   void handleGetJobsResponse(const http::Response& response,
                              const GetJobsCompletionHandler& onComplete,
                              const ErrorHandler& onError)
   {
      if (response.statusCode() != http::status::Ok)
      {
         Error error = clientError(errc::InvalidStatusCode,
                                   "Spawner get jobs endpoint returned invalid status: " +
                                      response.statusMessage(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      json::Value val;
      if (!json::parse(response.body(), &val))
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get jobs endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      if (val.type() != json::ArrayType)
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Spawner get jobs endpoint returned invalid response: " +
                                      response.body(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      std::vector<JobPtr> jobs;

      const json::Array& jobsArray = val.get_array();
      for (const json::Value& jobVal : jobsArray)
      {
         if (jobVal.type() != json::ObjectType)
         {
            Error error = clientError(errc::InvalidResponse,
                                      "Spawner get jobs endpoint response contained invalid job " +
                                         json::write(jobVal),
                                      ERROR_LOCATION);
            LOG_ERROR(error);
            continue;
         }

         const json::Object& jobObj = jobVal.get_obj();
         JobPtr job;

         Error error = Job::fromJson(jobObj, &job, false);
         if (error)
         {
            Error clientErr = clientError(errc::InvalidResponse,
                                          "Spawner get jobs endpoint response contained invalid job " +
                                             json::write(jobVal),
                                          ERROR_LOCATION,
                                          error);
            LOG_ERROR(clientErr);
            continue;
         }

         jobs.push_back(job);
      }

      onComplete(jobs);
   }

   void handleControlJobResponse(const http::Response& response,
                                 const ControlJobCompletionHandler& onComplete)
   {
      // to-do: better error handling
      onComplete(response.statusCode() == http::status::Ok);
   }

   Error getSessionPort(const std::string& jobId,
                        const std::string& username,
                        const GetSessionPortCompletionHandler& onComplete,
                        const ErrorHandler& errorHandler)
   {
      SharedThis instance = shared_from_this();
      boost::shared_ptr<std::string> pOutput(new std::string());

      Error error = getJobOutput(jobId, username,
       [=](const json::Object& outputJson)
       {
          std::string output;
          Error error = json::readObject(outputJson, "output", &output);
          if (error)
          {
             Error clientErr = clientError(errc::InvalidResponse,
                                           "Could not parse output json from job output stream: " +
                                              json::write(outputJson),
                                           ERROR_LOCATION,
                                           error);
             errorHandler(clientErr);
             return false;
          }

          (*pOutput) += output;

          boost::smatch matches ;
          if (boost::regex_search(*pOutput, matches, instance->portRegex_))
          {
             std::string port = matches[1];
             onComplete(port);
             return false;
          }

          return true;
       }, errorHandler);

      return error;
   }

   boost::shared_ptr<http::IAsyncClient> spawnerClient()
   {
      if (socketType_ == UnixSocket)
      {
         FilePath socketPath(address_);
         return boost::shared_ptr<http::IAsyncClient>(
                  new http::LocalStreamAsyncClient(ioService_, socketPath));
      }
      else
      {
         if (socketType_ == TcpSocket)
         {
            return boost::shared_ptr<http::IAsyncClient>(
                     new http::TcpIpAsyncClient(ioService_, address_, port_.get()));
         }
         else
         {
            return boost::shared_ptr<http::IAsyncClient>(
                     new http::TcpIpAsyncClientSsl(ioService_, address_, port_.get(), true));
         }
      }
   }

   typedef boost::shared_ptr<SpawnerClient> SharedThis;

   enum SocketType
   {
      UnixSocket,
      TcpSocket,
      SslSocket
   };

   boost::asio::io_service& ioService_;

   std::string address_;
   boost::optional<std::string> port_;
   SocketType socketType_;

   boost::regex portRegex_;
};

} // namespace client
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_CLIENT_HPP
