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

boost::shared_ptr<http::IAsyncClient> KubernetesApi::createKubernetesClient()
{
   boost::shared_ptr<http::IAsyncClient> pClient;

   if (protocol_ == "https")
   {
      pClient = boost::make_shared<http::TcpIpAsyncClientSsl>(ioService_, host_, port_, true);
   }
   else
   {
      pClient = boost::make_shared<http::TcpIpAsyncClient>(ioService_, host_, port_);
   }

   pClient->request().setHeader("Content-Type", "application/json");
   pClient->request().setHeader("Authorization", "Bearer " + authToken_);
   pClient->request().setHost(host_ + ":" + port_);

   return pClient;
}

std::string KubernetesApi::createApiUri(const std::string& relativeUri)
{
   http::URL url(http::URL::complete(baseUrl_, relativeUri));

   if (!url.isValid())
      return relativeUri;

   return url.path();
}

void KubernetesApi::getJob(const std::string& jobName,
                           const GetJobHandler& onGetJob,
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

void KubernetesApi::createJob(const json::Object& kubernetesJob,
                              const CreateJobHandler& onJobCreated,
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
