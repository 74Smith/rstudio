/*
 * LauncherClient.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "LauncherClient.hpp"

#include <boost/algorithm/string.hpp>

#include <core/http/Cookie.hpp>
#include <core/http/URL.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/AuthCookies.hpp>
#include <core/json/JsonRpc.hpp>
#include <shared_core/SafeConvert.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/SessionSignature.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "LauncherKey.hpp"

using namespace rstudio::core;
using namespace rstudio::job_launcher::impls;
using namespace boost::placeholders;

namespace rstudio {
namespace job_launcher {
namespace client {
namespace errc {

const boost::system::error_category& launcherCategory()
{
   static LauncherClientErrorCategory category;
   return category;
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

Error statusError(int statusCode,
                  const std::string& description,
                  const ErrorLocation& loc)
{
   Error error = clientError(errc::InvalidStatusCode, description, loc);
   error.addProperty("statusCode", statusCode);
   return error;
}

bool handleInvalidStatusResponse(const http::Response& response,
                                 const ErrorLocation& errorLocation,
                                 const ErrorHandler& onError)
{
   if (response.statusCode() != http::status::Ok)
   {
      onError(statusError(response.statusCode(),
                          "Job launcher returned error status: " + std::to_string(response.statusCode()) + ": " + response.statusMessage() + " json rpc error: " + response.body(),
                          errorLocation));
      return true;
   }

   return false;
}

bool handleNotFoundResponse(const std::string& jobId,
                            const http::Response& response,
                            const ErrorLocation& errorLocation,
                            const ErrorHandler& onError)
{
   if (response.statusCode() == http::status::NotFound)
   {
      onError(clientError(errc::ObjectNotFound,
                          "Job " + jobId + " not found: " + response.body(),
                          errorLocation));
      return true;
   }

   return false;
}

} // anonymous namespace

LauncherClient::LauncherClient(boost::asio::io_context& ioContext_,
                               const std::string& unixSocketAddress) :
   ioContext_(ioContext_),
   address_(unixSocketAddress),
   socketType_(UnixSocket),
   verifySslCerts_(false)
{
}

LauncherClient::LauncherClient(boost::asio::io_context& ioContext_,
                               const std::string& tcpAddress,
                               const std::string& port,
                               bool useSsl,
                               bool verifySslCerts) :
   ioContext_(ioContext_),
   address_(tcpAddress),
   port_(port),
   socketType_(useSsl ? SslSocket : TcpSocket),
   verifySslCerts_(useSsl && verifySslCerts)
{
}

Error LauncherClient::initialize()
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

Error LauncherClient::getSessionJob(const std::string& sessionIdentifier,
                                    const std::string& username,
                                    bool includePending,
                                    bool includeFinished,
                                    const GetJobCompletionHandler& onComplete,
                                    const ErrorHandler& onError)
{
   std::vector<std::string> tags { sessionIdentifier };

   std::vector<std::string> statuses {"Running"};
   if (includePending)
      statuses.push_back("Pending");
   if (includeFinished)
   {
      statuses.push_back("Finished");
      statuses.push_back("Killed");
      statuses.push_back("Failed");
      statuses.push_back("Canceled");
   }

   return getJobs({}, statuses, tags, username,
    [=](const std::vector<JobPtr>& jobs)
    {
       std::vector<JobPtr> jobCopies = jobs;

       if (jobCopies.size() == 0)
       {
          // no jobs found for the session
          Error error = clientError(errc::ObjectNotFound,
                                    "No jobs found for session " + sessionIdentifier,
                                    ERROR_LOCATION);
          onError(error);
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

     }, onError);
}

void LauncherClient::getEndpoints(const JobPtr& pJob,
                                  const std::string& containerPort,
                                  const std::string& username,
                                  const boost::regex& portRegex,
                                  const GetSessionEndpointsCompletionHandler& onComplete,
                                  const ErrorHandler& onError,
                                  bool requirePortBound)
{
   if (pJob->container && !pJob->container.get().image.empty() &&
       // Skip containers that have no exposed port list -- implicitly, this
       // means the container runtime uses the host network namespace, as in the
       // case of Singularity/Apptainer.
       pJob->exposedPorts.size() != 0)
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
         Error error = clientError(errc::ObjectNotFound,
                                   "Job Launcher returned no exposed port for job: " + pJob->id,
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      getJobSessionEndpoints(pJob,
                             safe_convert::numberToString(publishedPort.get()),
                             username,
                             portRegex,
                             onComplete,
                             onError,
                             requirePortBound);
   }
   else
   {
      getJobSessionEndpoints(pJob, username, portRegex, onComplete, onError);
   }
}

Error LauncherClient::getJobEndpoints(const std::string& jobId,
                                      const std::string& containerPort,
                                      const std::string& username,
                                      const boost::regex& portRegex,
                                      const GetSessionEndpointsCompletionHandler& onComplete,
                                      const ErrorHandler& onError,
                                      bool requirePortBound)
{
   SharedThis instance = shared_from_this();

   return getJobState(jobId, {"container", "exposedPorts", "id"}, username,
    [=](const JobPtr& pJob)
    {
       instance->getEndpoints(pJob, containerPort, username, portRegex, onComplete, onError, requirePortBound);
    }, onError);
}

Error LauncherClient::getSessionEndpoints(const std::string& sessionIdentifier,
                                          const std::string& containerPort,
                                          const std::string& username,
                                          const GetPortRegexFromJob& portRegexFunc,
                                          const GetSessionEndpointsCompletionHandler& onComplete,
                                          const ErrorHandler& onError,
                                          bool requirePortBound)
{
   // get all jobs associated with the session
   SharedThis instance = shared_from_this();

   return getSessionJob(sessionIdentifier, username, false, false,
    [=](const JobPtr& pJob)
    {
       instance->getEndpoints(pJob, containerPort, username, portRegexFunc(pJob), onComplete, onError, requirePortBound);
    }, onError);
}

Error LauncherClient::getJobSessionEndpoints(const JobPtr& pJob,
                                             const std::string& username,
                                             const boost::regex& portRegex,
                                             const GetSessionEndpointsCompletionHandler& onComplete,
                                             const ErrorHandler& onError)
{
   SharedThis instance = shared_from_this();
   const std::string& jobId = pJob->id;

   return getJobNetwork(jobId, username,
    [=](const std::vector<std::string>& ipAddresses)
    {
       if (ipAddresses.size() == 0)
       {
          Error error = clientError(errc::ObjectNotFound,
                                    "Job Launcher returned no IP addresses for job id " + jobId,
                                    ERROR_LOCATION);
          onError(error);
          return;
       }

       // Put hostnames first in the returned list since they are likely in the certs when SSL is used.
       // Otherwise, preserve the order.
       std::vector<std::string> sortedIpAddresses, ipAddressesOnly;
       for (std::string ipAddr : ipAddresses)
       {
          boost::system::error_code err;
          (void) boost::asio::ip::make_address(ipAddr, err);
          if (err)
             sortedIpAddresses.push_back(ipAddr);
          else
             ipAddressesOnly.push_back(ipAddr);
       }
       sortedIpAddresses.insert(sortedIpAddresses.end(), ipAddressesOnly.begin(), ipAddressesOnly.end());

       std::string ipAddrString;
       bool first = true;
       for (std::string ipAddr : sortedIpAddresses)
       {
          if (!first)
              ipAddrString += ", ";
          first = false;
          ipAddrString += ipAddr;
       }
       LOG_DEBUG_MESSAGE("Found ip-addresses for user: " + username + " job: " + jobId + " addresses: " + ipAddrString);

       // get the port that the session has bound to
       instance->getSessionPort(jobId, username, portRegex,
        [=](const std::string& port, bool https)
        {
           if (port.empty())
           {
              LOG_DEBUG_MESSAGE("No port found for user: " + username + " job: " + jobId);
              Error error = clientError(errc::JobFinished,
                                        "Output stream returned EOF with no port for job id " + jobId,
                                        ERROR_LOCATION);
              onError(error);
              return;
           }

           LOG_DEBUG_MESSAGE("Found port for user: " + username + " job: " + jobId + " port: " + port);

           SessionEndpoints endpoints;
           for (const std::string& ipAddress : sortedIpAddresses)
           {
              endpoints.push_back(SessionEndpoint{ipAddress, port, https ? "https" : "http"});
           }

           onComplete(endpoints, pJob);
       }, onError);
    }, onError);
}

Error LauncherClient::getJobSessionEndpoints(const JobPtr& pJob,
                                             const std::string& publishedPort,
                                             const std::string& username,
                                             const boost::regex& portRegex,
                                             const GetSessionEndpointsCompletionHandler& onComplete,
                                             const ErrorHandler& onError,
                                             bool requirePortBound)
{
   SharedThis instance = shared_from_this();
   const std::string& jobId = pJob->id;

   return getJobNetwork(jobId, username,
    [=](const std::vector<std::string>& ipAddresses)
    {
       if (ipAddresses.size() == 0)
       {
          Error error = clientError(errc::ObjectNotFound,
                                    "Job Launcher returned no IP addresses for job id " + jobId,
                                    ERROR_LOCATION);
          onError(error);
          return;
       }

       // Put hostnames first in the returned list since they are likely in the certs when SSL is used.
       // Otherwise, preserve the order.
       std::vector<std::string> sortedIpAddresses, ipAddressesOnly;
       for (std::string ipAddr : ipAddresses)
       {
          boost::system::error_code err;
          (void) boost::asio::ip::make_address(ipAddr, err);
          if (err)
             sortedIpAddresses.push_back(ipAddr);
          else
             ipAddressesOnly.push_back(ipAddr);
       }
       sortedIpAddresses.insert(sortedIpAddresses.end(), ipAddressesOnly.begin(), ipAddressesOnly.end());

       std::string ipAddrString;
       bool first = true;
       SessionEndpoints endpoints;
       for (const std::string& ipAddress : sortedIpAddresses)
       {
          endpoints.push_back({ipAddress, publishedPort, "http"});
          if (!first)
              ipAddrString += ", ";
          first = false;
          ipAddrString += ipAddress;
       }

       if (requirePortBound)
       {
          LOG_DEBUG_MESSAGE("Found ip-addresses for user: " + username + " job: " + jobId + " addresses: " + ipAddrString + " looking for session port");
          // ensure that the session port is bound
          // this ensures that we do not attempt to connect to the session
          // before it is actually available - works around an issue in Kubernetes services
          // where the connection can be hung if the application is not listening on the other end
          // (instead of receiving ECONNREFUSED)
          instance->getSessionPort(jobId, username, portRegex,
           [=](const std::string& port, bool https)
           {
              if (port.empty())
              {
                 Error error = clientError(errc::JobFinished,
                                           "Output stream returned EOF with no port for job id " + jobId,
                                           ERROR_LOCATION);
                 onError(error);
                 return;
              }

              SessionEndpoints modifiedEndpoints = endpoints;

              if (https)
              {
                 // fix up previously created endpoints to ensure https
                 for (SessionEndpoint& endpoint : modifiedEndpoints)
                    endpoint.protocol = "https";
              }

              LOG_DEBUG_MESSAGE("Found port for user: " + username + " job: " + jobId + " port: " + port);
              onComplete(modifiedEndpoints, pJob);
           }, onError);
       }
       else
       {
         onComplete(endpoints, pJob);
       }
    }, onError);
}

Error LauncherClient::getInfo(const std::string& username,
                              const GetInfoCompletionHandler& onComplete,
                              const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/info";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   pClient->execute(boost::bind(&LauncherClient::handleGetInfoResponse,
                                shared_from_this(), _1, onComplete, onError),
                    onError);

   return Success();
}

Error LauncherClient::getUser(const std::string& username,
                              const GetUserCompletionHandler& onComplete,
                              const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/user";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   LOG_DEBUG_MESSAGE("- Start launcher getUser request for: " + username);

   pClient->execute(boost::bind(&LauncherClient::handleGetUserResponse,
                                shared_from_this(), _1, onComplete, onError),
                    onError);

   return Success();
}

Error LauncherClient::getCluster(const std::string& cluster,
                                 const std::string& username,
                                 const GetClusterCompletionHandler& onComplete,
                                 const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/clusters";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   LOG_DEBUG_MESSAGE("Start cluster request: " + requestUri);

   pClient->execute(boost::bind(&LauncherClient::handleGetClustersResponse,
                                shared_from_this(), cluster, _1, onComplete, onError),
                    onError);

   return Success();
}

Error LauncherClient::getJobState(const std::string& jobId,
                                  const std::vector<std::string>& fields,
                                  const std::string& username,
                                  const GetJobCompletionHandler& onComplete,
                                  const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/jobs/" + jobId;

   if (!fields.empty())
   {
      std::string fieldsStr = boost::algorithm::join(fields, ",");
      requestUri += "?fields=" + fieldsStr;
   }

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   LOG_DEBUG_MESSAGE("Start launcher job state request: " + requestUri);

   pClient->execute(boost::bind(&LauncherClient::handleGetJobResponse,
                                shared_from_this(), _1, jobId, onComplete, onError),
                    onError);

   return Success();
}

Error LauncherClient::getJobs(const std::vector<std::string>& fields,
                              const std::vector<std::string>& statuses,
                              const std::vector<std::string>& tags,
                              const std::string& username,
                              const GetJobsCompletionHandler& onComplete,
                              const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();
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
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   pClient->execute(boost::bind(&LauncherClient::handleGetJobsResponse, shared_from_this(),
                                _1, onComplete, onError),
                    onError);

   return Success();
}

Error LauncherClient::getJobsStatus(const std::string& username,
                                    const OnJobsStatusHandler& onJobStatus,
                                    const ErrorHandler& onError,
                                    StreamHandlePtr* pStreamHandle,
                                    const http::ConnectHandler& connectHandler)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/jobs/status";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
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

   if (pStreamHandle)
      pStreamHandle->reset(new StreamHandle(pWeakClient));

   LOG_DEBUG_MESSAGE("- Launcher start job status request for: " + username);
   if (connectHandler)
      pClient->setConnectHandler(connectHandler);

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
       return chunkHandler(response, chunk, pChunkBuffer, cleanup, onJobStatus, onError);
    });

   return Success();
}

Error LauncherClient::getJobStatus(const std::string& jobId,
                                   const std::string& username,
                                   const OnJobStatusHandler& onJobStatus,
                                   const ErrorHandler& onError,
                                   StreamHandlePtr* pStreamHandle)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/jobs/" + jobId + "/status";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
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
      if (streamObject.isEmpty())
      {
         // empty object means the stream has ended - send an
         // empty status to indicate as much to the subscriber
         onJobStatus(std::string(), std::string());
         return false;
      }

      std::string status;
      Error error = json::readObject(streamObject, "status", status);
      if (error)
      {
         onError(error);
         return false;
      }

      // read optional status message
      std::string statusMessage;
      error = json::getOptionalParam(streamObject, "statusMessage", std::string(), &statusMessage);
      if (error)
      {
         onError(error);
         return false;
      }

      return onJobStatus(status, statusMessage);
   };

   if (pStreamHandle)
      pStreamHandle->reset(new StreamHandle(pWeakClient));

   LOG_DEBUG_MESSAGE("- Start launcher job status request: " + requestUri);

   pClient->execute(
    [=](const http::Response& response)
    {
       if (!handleNotFoundResponse(jobId, response, ERROR_LOCATION, onError))
       {
          onError(clientError(errc::InvalidResponse,
                              "Job status streaming endpoint returned non-stream: "
                                 + response.statusMessage() + ": " + response.body(),
                              ERROR_LOCATION));
       }
    },
    onError,
    [=](const http::Response& response, const std::string& chunk)
    {
       return chunkHandler(response, chunk, pChunkBuffer, cleanup, onData, onError);
    });

   return Success();
}

void LauncherClient::sendRequestToEndpoints(const boost::shared_ptr<SessionEndpoints>& pEndpoints,
                                            const boost::shared_ptr<const http::Request>& pRequest,
                                            const std::string& sessionId,
                                            const std::string& sessionSslCert,
                                            const bool verifyCerts,
                                            const std::string& verifyAddress,
                                            const int connectionTimeout,
                                            const http::ResponseHandler& onResponse,
                                            const ErrorHandler& onError)
{
   if (pEndpoints->size() == 0)
   {
      LOG_DEBUG_MESSAGE("No more endpoints for session: " + sessionId + " - returning connection refused error for: " + pRequest->host() + ": " + pRequest->uri());
      onError(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
      return;
   }

   SessionEndpoint endpoint = pEndpoints->front();
   pEndpoints->pop_front();

   const boost::posix_time::time_duration& timeoutDuration = connectionTimeout == 0 ?
                                                               boost::posix_time::time_duration(boost::posix_time::pos_infin) :
                                                               boost::posix_time::seconds(connectionTimeout);

   // create async client
   boost::shared_ptr<http::IAsyncClient> pClient;
   if (endpoint.protocol == "https")
   {
      pClient.reset(new http::TcpIpAsyncClientSsl(ioContext_, endpoint.host, endpoint.port,
                                                  verifyCerts,
                                                  sessionSslCert,
                                                  timeoutDuration, "", verifyAddress));
   }
   else
      pClient.reset(new http::TcpIpAsyncClient(ioContext_, endpoint.host, endpoint.port, timeoutDuration));

   pClient->request().assign(*pRequest);

   SharedThis instance = shared_from_this();

   LOG_DEBUG_MESSAGE("In sendRequestToEndpoints - trying endpoint: " + core::http::URL::formatAddress(endpoint.protocol, endpoint.host, endpoint.port) + pRequest->uri());

   pClient->execute(onResponse,
    [=](const Error& error)
    {
       LOG_DEBUG_MESSAGE("Error: " + error.asString() + " from endpoint: " + core::http::URL::formatAddress(endpoint.protocol, endpoint.host, endpoint.port) + pRequest->uri());

       // keep trying all other endpoints
       instance->sendRequestToEndpoints(pEndpoints, pRequest, sessionId, sessionSslCert, verifyCerts, verifyAddress, connectionTimeout, onResponse, onError);
    });
}

Error LauncherClient::commandJob(const std::string& jobId,
                                const std::string& username,
                                const std::string& command,
                                const ControlJobCompletionHandler& onComplete,
                                const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/jobs/" + jobId + "/control";

   json::Object payload;
   payload["operation"] = command;

   http::Request& req = pClient->request();
   req.setMethod("POST");
   req.setUri(requestUri);
   req.setBody(payload.write());
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   pClient->execute(boost::bind(&LauncherClient::handleControlJobResponse, shared_from_this(),
                                _1, jobId, onComplete, onError),
                    onError);

   return Success();
}

Error LauncherClient::submitJob(const std::string& username,
                                const impls::Job& job,
                                const GetJobCompletionHandler& onComplete,
                                const ErrorHandler& onError)
{
   http::ResponseHandler onHttp =
         boost::bind(&LauncherClient::handleGetJobResponse, shared_from_this(), _1, std::string(),
                     onComplete, onError);

   return submitJob(username, job, onHttp, onError);
}

Error LauncherClient::submitJob(const std::string& username,
                                const impls::Job& job,
                                const http::ResponseHandler& onComplete,
                                const ErrorHandler& errorHandler)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   http::Request& req = pClient->request();
   req.setMethod("POST");
   req.setUri("/v1/jobs");
   req.setBody(job.toJson().write());
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   LOG_DEBUG_MESSAGE("Launcher submitJob: " + job.toJson(true).writeFormatted());

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   // launch the session
   pClient->execute(onComplete, errorHandler);

   return Success();
}

Error LauncherClient::setLoadBalancerNodes(const std::string& username,
                                           const std::string& cluster,
                                           const json::Array& nodes,
                                           const SetLoadBalancerNodesCompletionHandler& onComplete,
                                           const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   http::Request& req = pClient->request();
   req.setMethod("POST");
   req.setUri("/v2/loadBalancerNodes");

   json::Object body;
   if (!cluster.empty())
      body["cluster"] = cluster;
   body["nodes"] = nodes;

   req.setBody(body.write());
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   http::ResponseHandler onHttp =
         boost::bind(&LauncherClient::handleSetLoadBalancerNodesResponse, shared_from_this(), _1,
                     onComplete, onError);

   pClient->execute(onHttp, onError);

   return Success();
}

Error LauncherClient::getJobOutput(const std::string& jobId,
                                   const std::string& username,
                                   const OnJobOutputHandler& onOutput,
                                   const ErrorHandler& onError,
                                   StreamHandlePtr* pStreamHandle)
{
   return getJobOutput(jobId, username, "", onOutput, onError, pStreamHandle);
}

Error LauncherClient::getJobOutput(const std::string& jobId,
                                   const std::string& username,
                                   const std::string& outputType,
                                   const OnJobOutputHandler& onOutput,
                                   const ErrorHandler& onError,
                                   StreamHandlePtr* pStreamHandle)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/jobs/" + jobId + "/output";

   if (!outputType.empty())
      requestUri.append("?type=").append(outputType);

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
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

  if (pStreamHandle)
     pStreamHandle->reset(new StreamHandle(pWeakClient));

   pClient->execute(
    [=](const http::Response& response)
    {
       if (handleNotFoundResponse(jobId, response, ERROR_LOCATION, onError))
         return;

       onError(clientError(errc::InvalidResponse,
                           "Job output streaming endpoint returned non-stream: "
                              + response.statusMessage() + ": " + response.body(),
                           ERROR_LOCATION));
    },
    onError,
    [=](const http::Response& resp, const std::string& chunk) mutable
    {
       return chunkHandler(resp, chunk, pOutput, cleanup, onOutput, onError);
    });

   return Success();
}

Error LauncherClient::getJobResourceUtilization(const std::string& jobId,
                                                const std::string& username,
                                                const OnJobResourceUtilizationHandler& onOutput,
                                                const ErrorHandler& onError,
                                                StreamHandlePtr* pStreamHandle)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/jobs/" + jobId + "/resourceUtilization";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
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

   if (pStreamHandle)
      pStreamHandle->reset(new StreamHandle(pWeakClient));

   LOG_DEBUG_MESSAGE("- Launcher start utilization request " + requestUri);

   pClient->execute(
    [=](const http::Response& response)
    {
       if (handleNotFoundResponse(jobId, response, ERROR_LOCATION, onError))
          return;

       // Returned for JobNotRunning error by job launcher
       if (response.statusCode() == http::status::Conflict)
       {
          onError(clientError(errc::ObjectNotFound,
                          "Job " + jobId + " not running",
                          ERROR_LOCATION));
          return;
       }

       onError(clientError(errc::InvalidResponse,
                           "Job resource utilization streaming endpoint returned non-stream: "
                              + response.statusMessage() + ": " + response.body(),
                           ERROR_LOCATION));
    },
    onError,
    [=](const http::Response& resp, const std::string& chunk) mutable
    {
       return chunkHandler(resp, chunk, pOutput, cleanup, onOutput, onError);
    });

   return Success();
}

Error LauncherClient::getMetrics(const std::string& username,
                                 const GetMetricsCompletionHandler& onComplete,
                                 const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v2/metrics";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   pClient->execute(boost::bind(&LauncherClient::handleGetMetricsResponse, shared_from_this(), _1, onComplete, onError), onError);

   return Success();
}

std::string LauncherClient::createLauncherAuthCookie(const std::string& username,
                                                     const http::Request& request)
{
   http::Cookie authCookie =
      http::secure_cookie::createSecureCookie(
         kUserIdCookie,
         username,
         request,
         boost::posix_time::time_duration(1, 0, 0, 0),
         boost::none);
   return authCookie.cookieHeaderValue();
}

bool LauncherClient::chunkHandler(const http::Response& response,
                                  const std::string& chunk,
                                  boost::shared_ptr<std::string> pChunkBuffer,
                                  const boost::function<void(void)>& cleanup,
                                  const boost::function<bool(const json::Object&)>& onData,
                                  const boost::function<void(const Error&)>& onError)
{
   if (response.statusCode() != http::status::Ok)
   {
      cleanup();

      onError(statusError(response.statusCode(),
                          "Invalid status code: " + response.statusMessage() + ": " + response.body(),
                          ERROR_LOCATION));
      return false;
   }

   if (chunk.empty())
   {
      cleanup();
      onData(json::Object());
      return false;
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
      if (value.parse(jsonStr) || !value.isObject())
      {
         cleanup();

         onError(clientError(errc::InvalidResponse,
                             "Received invalid object from stream: " +
                                jsonStr,
                             ERROR_LOCATION));
         return false;
      }

      const json::Object& jsonObject = value.getObject();

      *pChunkBuffer = pChunkBuffer->substr(pos + 1);

      bool continueStream = onData(jsonObject);
      if (!continueStream)
      {
         cleanup();
         return false;
      }

   }

   return true;
}

void LauncherClient::handleGetJobNetworkResponse(const http::Response& response,
                                                 const std::string& jobId,
                                                 const GetJobNetworkCompletionHandler& onComplete,
                                                 const ErrorHandler& onError)
{
   if (handleNotFoundResponse(jobId, response, ERROR_LOCATION, onError))
      return;

   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   json::Value val;
   if (val.parse(response.body()))
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher job network endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   if (!val.isObject())
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher job network endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   const json::Object& responseJson = val.getObject();

   auto iter = responseJson.find("ipAddresses");
   if (iter == responseJson.end())
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher job network endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   json::Value ipVal = (*iter).getValue();
   if (!ipVal.isArray())
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher job network endpoint ipAddresses field is not an array: " +
                                   ipVal.write(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   std::vector<std::string> ipAddresses;

   const json::Array& ipVals = ipVal.getArray();
   for (const json::Value& ipAddr : ipVals)
   {
      if (ipAddr.isString())
         ipAddresses.push_back(ipAddr.getString());
   }

   // sort the IP addresses to prefer IPv4 or IPv6 based on configuration
   bool preferIpv6 = server::getServerStringOption(kLoadBalancerIpType) == "ipv6";
   sortIpAddresses(ipAddresses, preferIpv6);

   onComplete(ipAddresses);
}

Error LauncherClient::getJobNetwork(const std::string& jobId,
                                    const std::string& username,
                                    const GetJobNetworkCompletionHandler& onComplete,
                                    const ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();

   std::string requestUri = "/v1/jobs/" + jobId + "/network";

   http::Request& req = pClient->request();
   req.setMethod("GET");
   req.setUri(requestUri);
   req.setHeader("Cookie", createLauncherAuthCookie(username, req));

   Error error = server_core::sessions::signRequest(launcherKey(), req, false);
   if (error)
      return error;

   pClient->execute(boost::bind(&LauncherClient::handleGetJobNetworkResponse, shared_from_this(),
                                _1, jobId, onComplete, onError),
                    onError);

   return Success();
}

void LauncherClient::handleGetInfoResponse(const http::Response& response,
                                           const GetInfoCompletionHandler& onComplete,
                                           const ErrorHandler& onError)
{
   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   json::Value val;
   if (val.parse(response.body()))
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get info endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   if (!val.isObject())
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get info endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   onComplete(val.getObject());
}

void LauncherClient::handleGetUserResponse(const http::Response& response,
                                           const GetUserCompletionHandler& onComplete,
                                           const ErrorHandler& onError)
{
   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   json::Value val;
   if (val.parse(response.body()))
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get user endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   if (!val.isObject())
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get user endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   LOG_DEBUG_MESSAGE("-- launcher getUser response: " + val.writeFormatted());

   onComplete(val.getObject());
}

void LauncherClient::handleGetClustersResponse(const std::string& clusterName,
                                               const http::Response& response,
                                               const GetClusterCompletionHandler& onComplete,
                                               const ErrorHandler& onError)
{
   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   json::Value clusters;
   if (clusters.parse(response.body()))
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get clusters endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   if (!clusters.isArray())
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get clusters endpoint returned invalid response: " +
                                   response.statusMessage() + " " + response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   const json::Array& clustersArray = clusters.getArray();

   for (const json::Value& cluster : clustersArray)
   {
      if (!cluster.isObject())
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Launcher get clusters endpoint returned invalid object in array: " +
                                      cluster.write(),
                                   ERROR_LOCATION);
         onError(error);
         return;
      }

      const json::Object& clusterObj = cluster.getObject();

      std::string name;
      Error error = json::readObject(clusterObj, "name", name);
      if (error)
      {
         Error clientErr = clientError(errc::InvalidResponse,
                                       "Launcher get clusters endpoint returned invalid object in array: " +
                                          cluster.write(),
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

void LauncherClient::handleGetJobResponse(const http::Response& response,
                                          const std::string& jobId,
                                          const GetJobCompletionHandler& onComplete,
                                          const ErrorHandler& onError)
{
   if (handleNotFoundResponse(jobId, response, ERROR_LOCATION, onError))
      return;

   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   json::Value val;
   if (val.parse(response.body()))
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get job endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   if (!val.isObject())
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get job endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   const json::Object& jobObj = val.getObject();
   JobPtr job;

   Error error = Job::fromJson(jobObj, &job, false);
   if (error)
   {
      Error clientErr = clientError(errc::InvalidResponse,
                                    "Launcher get job endpoint returned invalid job: " +
                                       response.body(),
                                    ERROR_LOCATION,
                                    error);
      onError(clientErr);
      return;
   }

   onComplete(job);
}

void LauncherClient::handleGetJobsResponse(const http::Response& response,
                                           const GetJobsCompletionHandler& onComplete,
                                           const ErrorHandler& onError)
{
   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   json::Value val;
   if (val.parse(response.body()))
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get jobs endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   if (!val.isArray())
   {
      Error error = clientError(errc::InvalidResponse,
                                "Launcher get jobs endpoint returned invalid response: " +
                                   response.body(),
                                ERROR_LOCATION);
      onError(error);
      return;
   }

   std::vector<JobPtr> jobs;

   const json::Array& jobsArray = val.getArray();

   for (const json::Value& jobVal : jobsArray)
   {
      if (!jobVal.isObject())
      {
         Error error = clientError(errc::InvalidResponse,
                                   "Launcher get jobs endpoint response contained invalid job " +
                                      jobVal.write(),
                                   ERROR_LOCATION);
         LOG_ERROR(error);
         continue;
      }

      const json::Object& jobObj = jobVal.getObject();
      JobPtr job;

      Error error = Job::fromJson(jobObj, &job, false);
      if (error)
      {
         Error clientErr = clientError(errc::InvalidResponse,
                                       "Launcher get jobs endpoint response contained invalid job " +
                                          jobVal.write(),
                                       ERROR_LOCATION,
                                       error);
         LOG_ERROR(clientErr);
         continue;
      }

      jobs.push_back(job);
   }

   onComplete(jobs);
}

void LauncherClient::handleGetMetricsResponse(const http::Response& response,
                                               const GetMetricsCompletionHandler& onComplete,
                                               const ErrorHandler& onError)
{
   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   onComplete(response.body());
}

void LauncherClient::handleSetLoadBalancerNodesResponse(const http::Response& response,
                                                        const SetLoadBalancerNodesCompletionHandler& onComplete,
                                                        const ErrorHandler& onError)
{
   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   onComplete();
}

void LauncherClient::handleControlJobResponse(const http::Response& response,
                                              const std::string& jobId,
                                              const ControlJobCompletionHandler& onComplete,
                                              const ErrorHandler& onError)
{
   if (handleNotFoundResponse(jobId, response, ERROR_LOCATION, onError))
      return;

   if (handleInvalidStatusResponse(response, ERROR_LOCATION, onError))
      return;

   onComplete();
}

Error LauncherClient::getSessionPort(const std::string& jobId,
                                     const std::string& username,
                                     const boost::regex& portRegex,
                                     const GetSessionPortCompletionHandler& onComplete,
                                     const ErrorHandler& onError)
{
   SharedThis instance = shared_from_this();
   boost::shared_ptr<std::string> pOutput(new std::string());


   LOG_DEBUG_MESSAGE("Start job output request to find session port for: " +  username + " with job: " + jobId);

   Error error = getJobOutput(jobId, username,
    [=](const json::Object& outputJson)
    {
       if (!outputJson.hasMember("output"))
       {
          LOG_DEBUG_MESSAGE("No port found - closing stream for: " +  username + " with job: " + jobId);

          // No port, so http vs. https is irrelevant
          onComplete("", false);
          return false;
       }

       std::string output;
       Error error = json::readObject(outputJson, "output", output);
       if (error)
       {
          Error clientErr = clientError(errc::InvalidResponse,
                                        "Could not parse output json from job output stream: " +
                                           outputJson.write(),
                                        ERROR_LOCATION,
                                        error);
          onError(clientErr);
          return false;
       }

       long outputCharsSeen = pOutput->size();
       (*pOutput) += output;

       boost::smatch matches;
       if (boost::regex_search(*pOutput, matches, portRegex))
       {
          std::string port = matches[1];
          std::string fullMatch = matches[0];
          // look for the string https only in the range of the regex match to eliminate false positives
          // the portRegex must include the port as the first capturing value and match the string https for SSL
          bool https = fullMatch.find("https") != std::string::npos;

          onComplete(port, https);
          return false;
       }
       if (outputCharsSeen == 0)
       {
          LOG_DEBUG_MESSAGE("No port found in first output chunk for: " + username + " with job: " + jobId +
                            " size: " + std::to_string(pOutput->size()));
       }
       outputCharsSeen = pOutput->size();

       // Need to trim the output in case the session never starts and generates output out of control
       size_t lastNewLineIx = pOutput->rfind('\n');
       if (lastNewLineIx != std::string::npos)
       {
          pOutput->erase(0, lastNewLineIx);
       }

       return true;
    }, onError);

   return error;
}

boost::shared_ptr<http::IAsyncClient> LauncherClient::launcherClient()
{
   if (socketType_ == UnixSocket)
   {
      FilePath socketPath(address_);
      return boost::shared_ptr<http::IAsyncClient>(
               new http::LocalStreamAsyncClient(ioContext_, socketPath));
   }
   else
   {
      if (socketType_ == TcpSocket)
      {
         return boost::shared_ptr<http::IAsyncClient>(
                  new http::TcpIpAsyncClient(ioContext_, address_, port_.get()));
      }
      else
      {
         return boost::shared_ptr<http::IAsyncClient>(
                  new http::TcpIpAsyncClientSsl(ioContext_, address_, port_.get(), verifySslCerts_));
      }
   }
}

std::string getJobEnvVar(const rstudio::job_launcher::impls::JobPtr pJob, const std::string envName)
{
   for (const std::pair<std::string, std::string>& env : pJob->environment)
   {
      if (env.first == envName)
         return env.second;
   }
   return std::string();
}

bool compareIpAddresses(const std::string& ip1, const std::string& ip2, bool preferIpv6)
{
   boost::system::error_code err1, err2;
   boost::asio::ip::address addr = boost::asio::ip::make_address(ip1, err1);
   boost::asio::ip::address addr2 = boost::asio::ip::make_address(ip2, err2);

   if (err1)
      return false; // put invalid IPs at the back
   if (err2)
      return true; // put invalid IPs at the back

   if (addr.is_v4() && addr2.is_v6())
      return !preferIpv6;
   else if (addr.is_v6() && addr2.is_v4())
      return preferIpv6;
   else // both IPv4 or both IPv6
      return ip1 < ip2;
}

void sortIpAddresses(std::vector<std::string>& ipAddresses, bool preferIpv6)
{
   std::sort(ipAddresses.begin(), ipAddresses.end(),
             [preferIpv6](const std::string& ip1, const std::string& ip2)
             {
                return compareIpAddresses(ip1, ip2, preferIpv6);
             });
}

} // namespace client
} // namespace job_launcher
} // namespace rstudio
