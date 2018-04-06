/*
 * KubernetesApi.cpp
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

#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/URL.hpp>

#include <spawner/Util.hpp>

#include "KubernetesApi.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;

KubernetesApi::KubernetesApi(boost::asio::io_service& ioService,
                             const std::string& baseUrl,
                             const std::string& authToken) :
   ioService_(ioService), baseUrl_(baseUrl), authToken_(authToken)
{
}

Error KubernetesApi::parseUrl()
{
   http::URL url(baseUrl_);
   if (!url.isValid())
      return systemError(boost::system::errc::invalid_argument, "Invalid Kubernetes URL", ERROR_LOCATION);

   protocol_ = url.protocol();
   host_ = url.hostname();
   port_ = url.portStr();
   apiBaseUri_ = url.path();

   return Success();
}

Error KubernetesApi::initialize()
{
   return parseUrl();
}

boost::shared_ptr<http::IAsyncClient> KubernetesApi::
createKubernetesClient(boost::asio::io_service& ioService)
{
   boost::shared_ptr<http::IAsyncClient> pClient;

   if (protocol_ == "https")
   {
      pClient = boost::make_shared<http::TcpIpAsyncClientSsl>(ioService, host_, port_, true);
   }
   else
   {
      pClient = boost::make_shared<http::TcpIpAsyncClient>(ioService, host_, port_);
   }

   pClient->request().setHeader("Content-Type", "application/json");
   pClient->request().setHeader("Authorization", "Bearer " + authToken_);
   pClient->request().setHost(host_ + ":" + port_);

   return pClient;
}

boost::shared_ptr<http::IAsyncClient> KubernetesApi::
createKubernetesClient()
{
   return createKubernetesClient(ioService_);
}

std::string KubernetesApi::createApiUri(const std::string& relativeUri)
{
   http::URL url(http::URL::complete(baseUrl_, relativeUri));

   if (!url.isValid())
      return relativeUri;

   return url.path();
}

std::string KubernetesApi::createApiUrl(const std::string& relativeUri)
{
   http::URL url(http::URL::complete(baseUrl_, relativeUri));

   if (!url.isValid())
      return relativeUri;

   return url.absoluteURL();
}

void KubernetesApi::getJob(const std::string& jobName,
                           const GetResourceHandler& onGetJob,
                           const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("GET");
   pClient->request().setUri(createApiUri("apis/batch/v1/namespaces/rstudio/jobs/" + jobName));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received get job response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Ok)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "getJob: " + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       json::Value value;
       json::parse(response.body(), &value);

       if (value.type() != json::ObjectType)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "getJob: returned invalid body: " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       onGetJob(value.get_obj());
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

void KubernetesApi::getJobsImpl(boost::asio::io_service& ioService,
                                const GetCollectionHandler& onGetJobs,
                                const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient(ioService);
   pClient->request().setMethod("GET");
   pClient->request().setUri(createApiUri("apis/batch/v1/namespaces/rstudio/jobs"));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received get jobs response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Ok)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "getJobs: " + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       json::Value value;
       json::parse(response.body(), &value);

       if (value.type() != json::ObjectType)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "getJobs: returned invalid body: " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       const json::Object& jobList = value.get_obj();

       json::Array items;
       Error error = json::readObject(jobList, "items", &items);
       if (error)
       {
          onError(error);
          return;
       }

       for (const json::Value& val : items)
       {
          if (val.type() != json::ObjectType)
          {
             onError(systemError(boost::system::errc::protocol_error,
                                 "getJobs: returned invalid body: " + response.body(),
                                 ERROR_LOCATION));
             return;
          }
       }

       onGetJobs(items);
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

void KubernetesApi::getJobs(const GetCollectionHandler& onGetJobs,
                            const http::ErrorHandler& onError)
{
   getJobsImpl(ioService_, onGetJobs, onError);
}

void KubernetesApi::getJobsSync(const GetCollectionHandler& onGetJobs,
                                const http::ErrorHandler& onError)
{
   boost::asio::io_service syncService;
   getJobsImpl(syncService, onGetJobs, onError);

   boost::system::error_code ec;
   syncService.run(ec);
   if (ec)
      onError(Error(ec, ERROR_LOCATION));
}

void KubernetesApi::createJob(const json::Object& kubernetesJob,
                              const CreateResourceHandler& onJobCreated,
                              const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("POST");
   pClient->request().setBody(json::write(kubernetesJob));
   pClient->request().setUri(createApiUri("apis/batch/v1/namespaces/rstudio/jobs"));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received post job response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Created)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "createJob: " + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       json::Value value;
       json::parse(response.body(), &value);

       if (value.type() != json::ObjectType)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "createJob: returned invalid body: " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       onJobCreated(value.get_obj());
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

void KubernetesApi::getServiceForJobImpl(boost::asio::io_service& ioService,
                                         const std::string& jobName,
                                         const GetResourceHandler& onGetService,
                                         const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient(ioService);
   pClient->request().setMethod("GET");
   pClient->request().setUri(
            createApiUri("api/v1/namespaces/rstudio/services?labelSelector=job-name=" + jobName));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received get service response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Ok)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "getService: " + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       json::Value value;
       json::parse(response.body(), &value);

       if (value.type() != json::ObjectType)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "getService: returned invalid body: " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       const json::Object& serviceList = value.get_obj();

       json::Array items;
       Error error = json::readObject(serviceList, "items", &items);
       if (error)
       {
          onError(error);
          return;
       }

       json::Object service;
       for (const json::Value& val : items)
       {
          if (val.type() != json::ObjectType)
          {
             onError(systemError(boost::system::errc::protocol_error,
                                 "getService: returned invalid body: " + response.body(),
                                 ERROR_LOCATION));
             return;
          }

          // should only be zero or one service per job
          service = val.get_obj();
       }

       onGetService(service);
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

void KubernetesApi::getServiceForJob(const std::string& jobName,
                                     const GetResourceHandler& onGetService,
                                     const http::ErrorHandler& onError)
{
   getServiceForJobImpl(ioService_, jobName, onGetService, onError);
}

void KubernetesApi::getServiceForJobSync(const std::string& jobName,
                                         const GetResourceHandler& onGetService,
                                         const http::ErrorHandler& onError)
{
   boost::asio::io_service syncService;
   getServiceForJobImpl(syncService, jobName, onGetService, onError);

   boost::system::error_code ec;
   syncService.run(ec);
   if (ec)
      onError(Error(ec, ERROR_LOCATION));
}

void KubernetesApi::createService(const json::Object& kubernetesService,
                                  const CreateResourceHandler& onServiceCreated,
                                  const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("POST");
   pClient->request().setBody(json::write(kubernetesService));
   pClient->request().setUri(createApiUri("api/v1/namespaces/rstudio/services"));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received post service response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Created)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "createService: " + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       json::Value value;
       json::parse(response.body(), &value);

       if (value.type() != json::ObjectType)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "createService: returned invalid body: " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       onServiceCreated(value.get_obj());
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

void KubernetesApi::deleteJob(const std::string& jobName,
                              const DeleteHandler& onJobDeleted,
                              const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("DELETE");
   pClient->request().setUri(createApiUri("apis/batch/v1/namespaces/rstudio/jobs/" + jobName));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received delete job response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Ok &&
           response.statusCode() != http::status::NotFound)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "deleteJob: " + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       onJobDeleted();
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

void KubernetesApi::deletePod(const std::string& podName,
                              const DeleteHandler& onPodDeleted,
                              const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("DELETE");
   pClient->request().setUri(createApiUri("api/v1/namespaces/rstudio/pods/" + podName + "?gracePeriodSeconds=0"));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received delete pod response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Ok &&
           response.statusCode() != http::status::NotFound)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "deletePod: " + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       onPodDeleted();
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

void KubernetesApi::getJobPods(const std::string& jobName,
                               const GetCollectionHandler onGetPods,
                               const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("GET");
   pClient->request().setUri(
            createApiUri("api/v1/namespaces/rstudio/pods?labelSelector=job-name=" + jobName));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received get job pods response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Ok)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "getJobPods: " + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       json::Value value;
       json::parse(response.body(), &value);

       if (value.type() != json::ObjectType)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "getJobPods: returned invalid body: " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       const json::Object& podList = value.get_obj();

       json::Array items;
       Error error = json::readObject(podList, "items", &items);
       if (error)
       {
          onError(error);
          return;
       }

       for (const json::Value& val : items)
       {
          if (val.type() != json::ObjectType)
          {
             onError(systemError(boost::system::errc::protocol_error,
                                 "getJobPods: returned invalid body: " + response.body(),
                                 ERROR_LOCATION));
             return;
          }
       }

       onGetPods(items);
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

void KubernetesApi::deleteJobPods(const std::string& jobName,
                                  const DeleteHandler& onPodsDeleted,
                                  const http::ErrorHandler& onError)
{
   SharedThis instance = shared_from_this();

   getJobPods(jobName,
    [=](const json::Array& pods)
    {
       boost::shared_ptr<std::atomic_bool> pError = boost::make_shared<std::atomic_bool>(false);
       boost::shared_ptr<std::atomic_uint> pNumComplete = boost::make_shared<std::atomic_uint>(0);
       unsigned int numPods = pods.size();

       for (const json::Value& val : pods)
       {
          const json::Object& pod = val.get_obj();

          json::Object metadata;
          Error error = json::readObject(pod, "metadata", &metadata);
          if (error)
          {
             onError(error);
             return;
          }

          std::string podName;
          error = json::readObject(metadata, "name", &podName);
          if (error)
          {
             onError(error);
             return;
          }

          instance->deletePod(podName,
           [=]()
           {
              if (pNumComplete->fetch_add(1) + 1 == numPods)
                 onPodsDeleted();
           },
           [=](const Error& error)
           {
              onError(error);
           });
       }
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

boost::shared_ptr<IWebsocketClient> KubernetesApi::createWsClient(const std::string& url)
{
   bool ssl = (protocol_ == "https");
   http::Headers headers = {{"Authorization", "Bearer " + authToken_}};

   if (ssl)
   {
     return boost::make_shared<WsClientSsl>(ioService_, url, headers);
   }
   else
   {
      return boost::make_shared<WsClient>(ioService_, url, headers);
   }
}

void KubernetesApi::writeStdinToPod(const std::string& podName,
                                    const std::string& stdin,
                                    const ActionCompleteHandler& onComplete,
                                    const http::ErrorHandler& onError)
{
   std::string url = createApiUrl("api/v1/namespaces/rstudio/pods/" + podName + "/attach?stdin=true");

   boost::shared_ptr<IWebsocketClient> pWsClient = createWsClient(url);

   pWsClient->execute(
    [=](const std::string& message)
    {
       std::string input;
       input.push_back('\0'); // indicates we are sending stdin
       input += stdin;
       input.push_back('\n');

       Error error = pWsClient->write(input);
       if (error)
       {
          onError(error);
          return;
       }

       pWsClient->close();
       onComplete();
    },
    [=](){},
    [=](const Error& error)
    {
       LOG_ERROR_MESSAGE("Could not write stdin for pod: " + podName);
       onError(error);
    });
}

void KubernetesApi::writeStdinToJob(const std::string& jobName,
                                    const std::string& stdin,
                                    const ActionCompleteHandler& onComplete,
                                    const http::ErrorHandler& onError)
{
   SharedThis instance = shared_from_this();

   getJobPods(jobName,
    [=](const json::Array& pods)
    {
       for (const json::Value& val : pods)
       {
          const json::Object& pod = val.get_obj();

          json::Object metadata;
          Error error = json::readObject(pod, "metadata", &metadata);
          if (error)
          {
             onError(error);
             return;
          }

          std::string podName;
          error = json::readObject(metadata, "name", &podName);
          if (error)
          {
             onError(error);
             return;
          }

          json::Object status;
          error = json::readObject(pod, "status", &status);
          if (error)
          {
             onError(error);
             return;
          }

          std::string phase;
          error = json::readObject(status, "phase", &phase);
          if (error)
          {
             onError(error);
             return;
          }

          if (phase == "Running")
          {
             // send stdin to the running pod - there SHOULD only be one pod, period,
             // but if for some reason there are multiple we will just try to send
             // to the first one running
             instance->writeStdinToPod(podName, stdin,
              [=]()
              {
              },
              [=](const Error& error)
              {
                 onError(error);
              });
             return;
          }
       }
    },
    [=](const Error& error)
    {
       onError(error);
    });
}

KubernetesApi::StreamHandleImpl::StreamHandleImpl(const boost::shared_ptr<http::IAsyncClient>& pClient) :
   pClient_(pClient)
{
}

KubernetesApi::StreamHandleImpl::~StreamHandleImpl()
{
   // gracefully close the connection when the stream handle has been disposed
   pClient_->close();
}

KubernetesApi::StreamHandle KubernetesApi::watchPods(const OnWatchUpdateHandler& onWatchUpdateHandler,
                                                     const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("GET");
   pClient->request().setUri(createApiUri("api/v1/namespaces/rstudio/pods?watch=true"));
   pClient->execute(
    [=](const http::Response& response)
    {
       onError(systemError(boost::system::errc::protocol_error,
                           "watchPods: received non-streaming response: " +
                              response.statusMessage() + " - " + response.body(),
                            ERROR_LOCATION));
       return;
    },
    [=](const Error& error)
    {
       onError(error);
    },
    [=](const http::Response& response, const std::string& chunk)
    {
       util::debugLog([&]() { return "Received watchPods chunk: " + chunk; });
       chunkData_ += chunk;

       // each chunk can potentially contain multiple objects, but each object
       // is delimited by a newline character - separate the chunks into objects
       while (true)
       {
          size_t pos = chunkData_.find('\n');
          if (pos == std::string::npos)
            break;

          std::string jsonObj = chunkData_.substr(0, pos);
          chunkData_ = chunkData_.substr(pos + 1);
          util::debugLog([&]() { return "Received watchPods object: " + jsonObj; });

          json::Value value;
          if (!json::parse(jsonObj, &value) ||
              value.type() != json::ObjectType)
          {
             pClient->close();

             onError(systemError(boost::system::errc::protocol_error,
                                 "watchpods: received non-json object chunk: " + chunk,
                                 ERROR_LOCATION));
             return;
          }

          onWatchUpdateHandler(value.get_obj());
       }
    });

   return boost::make_shared<StreamHandleImpl>(pClient);
}

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio
