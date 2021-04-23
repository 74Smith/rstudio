/*
 * KubernetesApi.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include "KubernetesApi.hpp"

#include <core/Base64.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/URL.hpp>

#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;

KubernetesApi::KubernetesApi(boost::asio::io_service& ioService,
                             const std::string& baseUrl,
                             const std::string& authToken,
                             const std::string& kubernetesNamespace,
                             bool verifySslCerts,
                             const std::string& certificateAuthority,
                             unsigned int collectionFetchLimit) :
   ioService_(ioService),
   baseUrl_(baseUrl),
   authToken_(authToken),
   kubernetesNamespace_(kubernetesNamespace),
   verifySslCerts_(verifySslCerts),
   certificateAuthority_(certificateAuthority)

{
   fetchLimitStr_ = "limit=" + safe_convert::numberToString(collectionFetchLimit);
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

Error KubernetesApi::decodeCertificateAuthority()
{
   // if no cert authority was specified, do not attempt to decode it
   if (certificateAuthority_.empty())
      return Success();

   std::string certAuthority;
   Error error = base64::decode(certificateAuthority_, &certAuthority);
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not base64 decode certificate-authority");
      return error;
   }

   // successfully base64 decoded the cert data - overwrite the
   // variable with decoded cert data as that is what needs to be
   // passed to the SSL client
   certificateAuthority_ = certAuthority;
   return Success();
}

Error KubernetesApi::initialize()
{
   Error error = parseUrl();
   if (error)
      return error;

   return decodeCertificateAuthority();
}

boost::shared_ptr<http::IAsyncClient> KubernetesApi::
createKubernetesClient(boost::asio::io_service& ioService)
{
   boost::shared_ptr<http::IAsyncClient> pClient;

   if (protocol_ == "https")
   {
      pClient = boost::make_shared<http::TcpIpAsyncClientSsl>(ioService,
                                                              host_,
                                                              port_,
                                                              verifySslCerts_,
                                                              certificateAuthority_);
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

void KubernetesApi::getResourceImpl(boost::asio::io_service& ioService,
                                    const std::string& url,
                                    const GetResourceHandler& onGetResource,
                                    const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient(ioService);
   pClient->request().setMethod("GET");
   pClient->request().setUri(url);
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received get resource response from " + url + ": " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Ok)
       {
          Error error = systemError(boost::system::errc::protocol_error,
                                    "Error retrieving resource at " + url + ": " +
                                       response.statusMessage() + " - " + response.body(),
                                     ERROR_LOCATION);
          error.addProperty("StatusCode", response.statusCode());

          onError(error);
          return;
       }

       json::Value value;
       value.parse(response.body());

       if (!value.isObject())
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "Invalid body returned from get resource at " + url + ": " +
                                 response.body(),
                              ERROR_LOCATION));
          return;
       }

       onGetResource(value.getObject());
    }, onError);
}

void KubernetesApi::getResource(const std::string& url,
                                const GetResourceHandler& onGetResource,
                                const http::ErrorHandler& onError)
{
   getResourceImpl(ioService_, url, onGetResource, onError);
}

void KubernetesApi::getResourceSync(const std::string& url,
                                    const GetResourceHandler& onGetResource,
                                    const http::ErrorHandler& onError)
{
   Error error = syncCall(&KubernetesApi::getResourceImpl, url, onGetResource, onError);
   if (error)
      onError(error);
}

void KubernetesApi::getCollectionImpl(boost::asio::io_service& ioService,
                                      const std::string& url,
                                      const GetCollectionHandler& onGetCollection,
                                      const http::ErrorHandler& onError)
{
   // work bound to the passed in io_service is created on first invocation
   // this is necessary if this method was invoked as a syncCall, as we need to keep the
   // io_service running until all of our API calls to Kubernetes have finished
   // otherwise, the first call to Kubernetes would cause the io_service to complete its run loop
   getCollectionImpl(ioService,
                     url,
                     onGetCollection,
                     onError,
                     boost::make_shared<json::Array>(),
                     boost::make_shared<boost::asio::io_service::work>(ioService),
                     std::string());
}

void KubernetesApi::getCollectionImpl(boost::asio::io_service& ioService,
                                      const std::string& url,
                                      const GetCollectionHandler& onGetCollection,
                                      const http::ErrorHandler& onError,
                                      const boost::shared_ptr<json::Array>& pItems,
                                      const boost::shared_ptr<boost::asio::io_service::work>& pWork,
                                      const std::string& continueStr)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient(ioService);
   pClient->request().setMethod("GET");

   std::string modifiedUrl = http::util::addQueryParam(url, fetchLimitStr_);
   if (!continueStr.empty())
      modifiedUrl = http::util::addQueryParam(modifiedUrl, "continue=" + continueStr);

   pClient->request().setUri(modifiedUrl);

   SharedThis instance = shared_from_this();
   auto onResponse = [&ioService, url, modifiedUrl, onGetCollection, onError, pItems, pWork, instance]
   (const http::Response& response) mutable
   {
      util::debugLog([&](){ return "Received get collection response from " + modifiedUrl
                               + ": " + response.statusMessage() + " - " + response.body(); });

      if (response.statusCode() != http::status::Ok)
      {
         onError(systemError(boost::system::errc::protocol_error,
                             "Error retrieving collection at " + modifiedUrl + ": " +
                                response.statusMessage() + " - " + response.body(),
                             ERROR_LOCATION));
         return;
      }

      json::Value value;
      value.parse(response.body());

      if (!value.isObject())
      {
         onError(systemError(boost::system::errc::protocol_error,
                             "Invalid body returned from get collection at " + modifiedUrl
                                + ": " + response.body(),
                             ERROR_LOCATION));
         return;
      }

      const json::Object& list = value.getObject();

      json::Object metadata;
      json::Array items;
      Error error = json::readObject(list,
                                     "metadata", metadata,
                                     "items", items);
      if (error)
      {
         onError(error);
         return;
      }

      // if the service has indicated that there are more items than our specified per-call limit,
      // we need to keep reading from the collection with the continue value until no such value is returned
      std::string continueStr;
      error = json::getOptionalParam(metadata, "continue", std::string(), &continueStr);
      if (error)
      {
         onError(error);
         return;
      }

      for (const json::Value& val : items)
      {
         if (!val.isObject())
         {
            onError(systemError(boost::system::errc::protocol_error,
                                "Invalid body returned from get resource at " + modifiedUrl
                                   + ": " + response.body(),
                                ERROR_LOCATION));
            return;
         }

         pItems->push_back(val);
      }

      if (continueStr.empty())
      {
         // lack of continue string on the Kubernetes object indicates that
         // there are no more items - invoke callback
         onGetCollection(*pItems);
      }
      else
      {
         // call the endpoint again with a modified continue value to continue
         // fetching items from the collection
         instance->getCollectionImpl(ioService, url, onGetCollection, onError, pItems, pWork, continueStr);
      }
   };

   pClient->execute(onResponse, onError);
}

void KubernetesApi::getCollection(const std::string& url,
                                  const GetCollectionHandler& onGetCollection,
                                  const http::ErrorHandler& onError)
{
   getCollectionImpl(ioService_, url, onGetCollection, onError);
}

void KubernetesApi::getCollectionSync(const std::string& url,
                                      const GetCollectionHandler& onGetCollection,
                                      const http::ErrorHandler& onError)
{
   Error error = syncCall<KubernetesApi,
                          void,
                          const std::string&,
                          const GetCollectionHandler&,
                          const http::ErrorHandler&>(&KubernetesApi::getCollectionImpl,
                                                     url,
                                                     onGetCollection,
                                                     onError);
   if (error)
      onError(error);
}

void KubernetesApi::createResourceImpl(boost::asio::io_service& ioService,
                                       const std::string& url,
                                       const json::Object& resource,
                                       const CreateResourceHandler& onResourceCreated,
                                       const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient(ioService);
   pClient->request().setMethod("POST");
   pClient->request().setBody(resource.write());
   pClient->request().setUri(url);
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received post resource response from " + url + ": " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Created)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "Invalid status returned from create resource at " + url + ": "
                                 + response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       json::Value value;
       value.parse(response.body());

       if (!value.isObject())
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "Invalid body returned from create resource at " + url +
                                 ": " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       onResourceCreated(value.getObject());
    }, onError);
}

void KubernetesApi::createResource(const std::string& url,
                                   const json::Object& resource,
                                   const CreateResourceHandler& onResourceCreated,
                                   const http::ErrorHandler& onError)
{
   createResourceImpl(ioService_, url, resource, onResourceCreated, onError);
}

void KubernetesApi::createResourceSync(const std::string& url,
                                       const json::Object& resource,
                                       const CreateResourceHandler& onResourceCreated,
                                       const http::ErrorHandler& onError)
{
   Error error = syncCall(&KubernetesApi::createResourceImpl, url, resource, onResourceCreated, onError);
   if (error)
      onError(error);
}

void KubernetesApi::deleteResourceImpl(boost::asio::io_service& ioService,
                                       const std::string& url,
                                       const DeleteHandler& onResourceDeleted,
                                       const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient(ioService);
   pClient->request().setMethod("DELETE");
   pClient->request().setUri(url);
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received delete resource response from " + url + ": " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Ok &&
           response.statusCode() != http::status::NotFound)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "Invalid status retruned for delete resource from " + url + ": " +
                                 response.statusMessage() + " - " + response.body(),
                              ERROR_LOCATION));
          return;
       }

       onResourceDeleted();
    }, onError);
}

void KubernetesApi::deleteResource(const std::string& url,
                                   const DeleteHandler& onResourceDeleted,
                                   const http::ErrorHandler& onError)
{
   deleteResourceImpl(ioService_, url, onResourceDeleted, onError);
}

void KubernetesApi::deleteResourceSync(const std::string& url,
                                       const DeleteHandler& onResourceDeleted,
                                       const http::ErrorHandler& onError)
{
   syncCall(&KubernetesApi::deleteResourceImpl, url, onResourceDeleted, onError);
}

void KubernetesApi::getNodes(const GetCollectionHandler& onGetNodes,
                             const http::ErrorHandler& onError)
{
   getCollection(createApiUri("api/v1/nodes"),
                 onGetNodes,
                 onError);
}

void KubernetesApi::getJob(const std::string& jobName,
                           const GetResourceHandler& onGetJob,
                           const http::ErrorHandler& onError)
{
   getResource(createApiUri("apis/batch/v1/namespaces/" + kubernetesNamespace_ + "/jobs/" + jobName),
               onGetJob,
               onError);
}

void KubernetesApi::getJobs(const GetCollectionHandler& onGetJobs,
                            const http::ErrorHandler& onError)
{
   getCollection(createApiUri("apis/batch/v1/namespaces/" + kubernetesNamespace_ + "/jobs"),
                 onGetJobs,
                 onError);
}

void KubernetesApi::getJobsSync(const GetCollectionHandler& onGetJobs,
                                const http::ErrorHandler& onError)
{
   getCollectionSync(createApiUri("apis/batch/v1/namespaces/" + kubernetesNamespace_ + "/jobs"),
                     onGetJobs,
                     onError);
}

void KubernetesApi::createJob(const json::Object& kubernetesJob,
                              const CreateResourceHandler& onJobCreated,
                              const http::ErrorHandler& onError)
{
   createResource(createApiUri("apis/batch/v1/namespaces/" + kubernetesNamespace_ + "/jobs"),
                  kubernetesJob,
                  onJobCreated,
                  onError);
}

void KubernetesApi::getServices(const GetCollectionHandler& onGetServices,
                                const http::ErrorHandler& onError)
{
   getCollection(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ + "/services"),
                 onGetServices,
                 onError);
}

void KubernetesApi::getServicesSync(const GetCollectionHandler& onGetServices,
                                    const http::ErrorHandler& onError)
{
   getCollectionSync(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ + "/services"),
                     onGetServices,
                     onError);
}

void KubernetesApi::getJobServiceImpl(boost::asio::io_service& ioService,
                                      const std::string& jobName,
                                      const GetResourceHandler& onGetService,
                                      const http::ErrorHandler& onError)
{
   auto getServiceFromCollection = [=](const json::Array& collection)
   {
      json::Object service;
      if (collection.getSize() > 0)
      {
         service = collection.getValueAt(0).getObject();
      }
      return service;
   };

   getCollectionImpl(ioService,
                     createApiUri("api/v1/namespaces/" + kubernetesNamespace_ +
                                  "/services?labelSelector=job-name=" + jobName),
                     [=](const json::Array& collection){onGetService(getServiceFromCollection(collection));},
                     onError);

}

void KubernetesApi::getJobService(const std::string& jobName,
                                  const GetResourceHandler& onGetService,
                                  const http::ErrorHandler& onError)
{
   getJobServiceImpl(ioService_, jobName, onGetService, onError);
}

void KubernetesApi::getJobServiceSync(const std::string& jobName,
                                      const GetResourceHandler& onGetService,
                                      const http::ErrorHandler& onError)
{
   syncCall(&KubernetesApi::getJobServiceImpl, jobName, onGetService, onError);
}

void KubernetesApi::createService(const json::Object& kubernetesService,
                                  const CreateResourceHandler& onServiceCreated,
                                  const http::ErrorHandler& onError)
{
   createResource(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ + "/services"),
                  kubernetesService,
                  onServiceCreated,
                  onError);
}

void KubernetesApi::fullyDeleteJob(const std::string& jobName,
                                   const DeleteHandler& onJobFullyDeleted,
                                   const http::ErrorHandler& onError)
{
   deleteJob(jobName,
    [=]()
    {
       deleteJobService(jobName,
        [=]()
        {
           deleteJobPods(jobName, onJobFullyDeleted, onError);
        },
        onError);
    },
    onError);
}

void KubernetesApi::deleteJob(const std::string& jobName,
                              const DeleteHandler& onJobDeleted,
                              const http::ErrorHandler& onError)
{
   deleteResource(createApiUri("apis/batch/v1/namespaces/" + kubernetesNamespace_ + "/jobs/" + jobName),
                  onJobDeleted,
                  onError);
}

void KubernetesApi::deletePod(const std::string& podName,
                              const DeleteHandler& onPodDeleted,
                              const http::ErrorHandler& onError)
{
   deleteResource(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ +
                               "/pods/" + podName + "?gracePeriodSeconds=0"),
                  onPodDeleted,
                  onError);
}

void KubernetesApi::deleteService(const std::string& serviceName,
                                  const DeleteHandler& onServiceDeleted,
                                  const http::ErrorHandler& onError)
{
   deleteResource(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ +
                               "/services/" + serviceName + "?gracePeriodSeconds=0"),
                  onServiceDeleted,
                  onError);
}

void KubernetesApi::getPods(const GetCollectionHandler& onGetPods,
                            const http::ErrorHandler& onError)
{
   getCollection(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ + "/pods"),
                 onGetPods,
                 onError);
}

void KubernetesApi::getPodsSync(const GetCollectionHandler& onGetPods,
                                const http::ErrorHandler& onError)
{
   getCollectionSync(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ + "/pods"),
                     onGetPods,
                     onError);
}

void KubernetesApi::getJobPods(const std::string& jobName,
                               const GetCollectionHandler& onGetPods,
                               const http::ErrorHandler& onError)
{
   getCollection(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ +
                              "/pods?labelSelector=job-name=" + jobName),
                 onGetPods,
                 onError);
}

void KubernetesApi::getJobPodsSync(const std::string& jobName,
                                   const GetCollectionHandler& onGetPods,
                                   const http::ErrorHandler& onError)
{
   getCollectionSync(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ +
                                  "/pods?labelSelector=job-name=" + jobName),
                     onGetPods,
                     onError);
}

void KubernetesApi::deleteJobPods(const std::string& jobName,
                                  const DeleteHandler& onPodsDeleted,
                                  const http::ErrorHandler& onError)
{
   SharedThis instance = shared_from_this();

   getJobPods(jobName,
    [=](const json::Array& pods)
    {
       unsigned int numPods = pods.getSize();

       if (numPods == 0)
       {
          onPodsDeleted();
          return;
       }

       boost::shared_ptr<std::atomic_bool> pError = boost::make_shared<std::atomic_bool>(false);
       boost::shared_ptr<std::atomic_uint> pNumComplete = boost::make_shared<std::atomic_uint>(0);

       for (const json::Value& val : pods)
       {
          const json::Object& pod = val.getObject();

          json::Object metadata;
          Error error = json::readObject(pod, "metadata", metadata);
          if (error)
          {
             onError(error);
             return;
          }

          std::string podName;
          error = json::readObject(metadata, "name", podName);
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
           }, onError);
       }
    }, onError);
}

void KubernetesApi::deleteJobService(const std::string& jobName,
                                     const DeleteHandler& onServiceDeleted,
                                     const http::ErrorHandler& onError)
{
   SharedThis instance = shared_from_this();

   getJobService(jobName,
    [=](const json::Object& service)
    {
       if (service.isEmpty())
       {
          onServiceDeleted(); // no service
          return;
       }

       json::Object metadata;
       Error error = json::readObject(service, "metadata", metadata);
       if (error)
       {
          onError(error);
          return;
       }

       std::string serviceName;
       error = json::readObject(metadata, "name", serviceName);
       if (error)
       {
          onError(error);
          return;
       }

       instance->deleteService(serviceName, onServiceDeleted, onError);
    }, onError);
}

boost::shared_ptr<IWebsocketClient> KubernetesApi::createWsClient(const std::string& url)
{
   bool useSsl = (protocol_ == "https");
   http::Headers headers = {{"Authorization", "Bearer " + authToken_}};

   if (useSsl)
   {
     return boost::make_shared<WsClientSsl>(ioService_, url, headers, verifySslCerts_, certificateAuthority_);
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
   std::string url = createApiUrl("api/v1/namespaces/" + kubernetesNamespace_ +
                                  "/pods/" + podName + "/attach?stdin=true");

   boost::shared_ptr<IWebsocketClient> pWsClient = createWsClient(url);

   pWsClient->execute(
    [=]()
    {
    },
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
          pWsClient->close();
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

void KubernetesApi::execPod(const std::string& podName,
                            const std::string& commandStr,
                            const ActionCompleteHandler& onComplete,
                            const http::ErrorHandler& onError)
{
   std::string commandParam = "command=%2Fbin%2Fbash";
   std::string url = createApiUrl("api/v1/namespaces/" + kubernetesNamespace_ + "/pods/" + podName +
                                  "/exec?" + commandParam + "&stdin=true&stdout=true&stderr=true");

   boost::shared_ptr<IWebsocketClient> pWsClient = createWsClient(url);
   boost::shared_ptr<bool> pCommandSent = boost::make_shared<bool>(false);

   pWsClient->execute(
    [=]()
    {
    },
    [=](const std::string& message)
    {
       if (!*pCommandSent)
       {
          std::string input;
          input.push_back('\0'); // write to stdin
          input += (commandStr + "\n");

          Error error = pWsClient->write(input);
          if (error)
          {
             onError(error);
             pWsClient->close();
             return;
          }

          *pCommandSent = true;

          pWsClient->close();
          onComplete();
       }
    },
    [=](){},
    [=](const Error& error)
    {
       LOG_ERROR_MESSAGE("Could not exec command for pod: " + podName);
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
          const json::Object& pod = val.getObject();

          json::Object metadata;
          json::Object status;
          Error error = json::readObject(pod,
                                         "metadata", metadata,
                                         "status", status);
          if (error)
          {
             onError(error);
             return;
          }

          std::string podName;
          error = json::readObject(metadata, "name", podName);
          if (error)
          {
             onError(error);
             return;
          }

          std::string phase;
          error = json::readObject(status, "phase", phase);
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
             instance->writeStdinToPod(podName, stdin, onComplete, onError);
             return;
          }
       }
    },
    onError);
}

void KubernetesApi::getPodMetrics(const std::string& podName,
                                  const GetResourceHandler& onComplete,
                                  const http::ErrorHandler& onError)
{
   getResource(createApiUri("apis/metrics.k8s.io/v1beta1/namespaces/" + kubernetesNamespace_ +
                            "/pods/" + podName),
               onComplete,
               onError);
}

KubernetesApi::StreamHandleImpl::StreamHandleImpl(const boost::shared_ptr<http::IAsyncClient>& pClient) :
   pClient_(pClient)
{
}

KubernetesApi::StreamHandleImpl::~StreamHandleImpl()
{
   if (boost::shared_ptr<http::IAsyncClient> client = pClient_.lock())
   {
      // gracefully close the connection when the stream handle has been disposed
      client->close();
   }
}

KubernetesApi::StreamHandle KubernetesApi::watch(const std::string& uri,
                                                 const boost::optional<unsigned int>& watchTimeoutSeconds,
                                                 const boost::optional<std::string>& resourceVersion,
                                                 const OnWatchUpdateHandler& onWatchUpdateHandler,
                                                 const http::ErrorHandler& onError)
{
   std::string modifiedUri = uri;

   if (watchTimeoutSeconds)
   {
      std::string timeoutStr = safe_convert::numberToString(watchTimeoutSeconds.get());
      modifiedUri += "&timeoutSeconds=" + timeoutStr;
   }

   if (resourceVersion)
   {
      modifiedUri += "&resourceVersion=" + resourceVersion.get();
   }

   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("GET");
   pClient->request().setUri(createApiUri(modifiedUri));
   boost::weak_ptr<http::IAsyncClient> weak(pClient);

   boost::shared_ptr<boost::atomic_bool> pError = boost::make_shared<boost::atomic_bool>(false);
   boost::shared_ptr<std::string> pChunkData = boost::make_shared<std::string>();

   // create a timer to forcefully close the Kubernetes connection if it seems it is in a hanging state
   // we have observed that sometimes Kubernetes will accept the watch connection and fail to spit
   // out any data or close the connection on its end, leaving connections permanently hung
   // and requiring a process restart to get things working again
   boost::shared_ptr<boost::asio::deadline_timer> pTimer =
         boost::make_shared<boost::asio::deadline_timer>(ioService_);

   auto onTimer = [=](const boost::system::error_code& ec)
   {
      if (ec == boost::asio::error::operation_aborted)
         return;

      util::debugLog([&]() { return "Watch " + modifiedUri + " timed out on our end"; });

      // ensure client is closed
      if (boost::shared_ptr<http::IAsyncClient> client = weak.lock())
         client->close();

      // only deliver an error if one was not already delivered - we don't want to
      // have the caller handling multiple errors for the same stream
      bool errorPreviouslyDelivered = pError->exchange(true);
      if (!errorPreviouslyDelivered)
      {
         onError(systemError(boost::system::errc::protocol_error,
                             "watch " + modifiedUri + ": timed out on our end",
                              ERROR_LOCATION));
         return;
      }
   };

   if (watchTimeoutSeconds)
   {
      // expire a little bit after when Kubernetes should expire the watch
      pTimer->expires_from_now(boost::posix_time::seconds(watchTimeoutSeconds.get() + 15));
      pTimer->async_wait(onTimer);
   }

   // start the watch!
   pClient->execute(
    [=](const http::Response& response)
    {
       // unexpected non-chunk response
       pTimer->cancel();
       bool errorPreviouslyDelivered = pError->exchange(true);
       if (!errorPreviouslyDelivered)
       {
          onError(systemError(boost::system::errc::protocol_error,
                              "watch " + modifiedUri + ": received non-streaming response: " +
                                 response.statusMessage() + " - " + response.body(),
                               ERROR_LOCATION));
       }
       return;
    },
    onError,
    [=](const http::Response& response, const std::string& chunk)
    {
       util::debugLog([&]() { return "Received watch " + modifiedUri + " chunk: " + chunk; });

       if (chunk.empty())
       {
          // connection was closed by the Kubernetes server
          // signal failure
          pTimer->cancel();
          bool errorPreviouslyDelivered = pError->exchange(true);
          if (!errorPreviouslyDelivered)
          {
             onError(systemError(boost::system::errc::connection_reset,
                                 "watch " + modifiedUri + ": connection closed by Kubernetes",
                                 ERROR_LOCATION));
          }
          return true;
       }

       // acquire lock - this callback can run on multiple threads and accesses a non-temporary string
       // this lock ensures that the state of the string is consistent across threads
       // this most likely should not be needed, but it IS possible we'd run into problems without it
       boost::unique_lock<boost::mutex> lock(mutex_);
       *pChunkData += chunk;

       // each chunk can potentially contain multiple objects, but each object
       // is delimited by a newline character - separate the chunks into objects
       while (true)
       {
          size_t pos = pChunkData->find('\n');
          if (pos == std::string::npos)
            break;

          std::string jsonObj = pChunkData->substr(0, pos);
          *pChunkData = pChunkData->substr(pos + 1);
          util::debugLog([&]() { return "Received watch " + modifiedUri + " object: " + jsonObj; });

          json::Value value;
          if (value.parse(jsonObj) ||
              !value.isObject())
          {
             // capture weak reference of the client here, otherwise
             // the client would hold a strong reference to itself (within its callbacks)
             // and never be freed
             if (boost::shared_ptr<http::IAsyncClient> client = weak.lock())
                client->close();

             pTimer->cancel();
             bool errorPreviouslyDelivered = pError->exchange(true);
             if (!errorPreviouslyDelivered)
             {
                onError(systemError(boost::system::errc::protocol_error,
                                    "watch " + modifiedUri + ": received non-json object chunk: " + chunk,
                                    ERROR_LOCATION));
             }
             return true;
          }

          onWatchUpdateHandler(value.getObject());
       }

       return true;
    });

   return boost::make_shared<StreamHandleImpl>(pClient);
}

KubernetesApi::StreamHandle KubernetesApi::watchPods(const boost::optional<unsigned int>& watchPodsTimeout,
                                                     const boost::optional<std::string>& resourceVersion,
                                                     const OnWatchUpdateHandler& onWatchUpdateHandler,
                                                     const http::ErrorHandler& onError)
{
   std::string uri = "api/v1/namespaces/" + kubernetesNamespace_ + "/pods?watch=true";
   return watch(uri, watchPodsTimeout, resourceVersion, onWatchUpdateHandler, onError);
}

KubernetesApi::StreamHandle KubernetesApi::watchEvents(const boost::optional<unsigned int>& eventWatchTimeoutSeconds,
                                                       const boost::optional<std::string>& resourceVersion,
                                                       const OnWatchUpdateHandler& onWatchUpdateHandler,
                                                       const http::ErrorHandler& onError)
{
   std::string uri = "api/v1/namespaces/" + kubernetesNamespace_ + "/events?watch=true";
   return watch(uri, eventWatchTimeoutSeconds, resourceVersion, onWatchUpdateHandler, onError);
}

KubernetesApi::StreamHandle KubernetesApi::watchServices(const boost::optional<unsigned int>& serviceWatchTimeoutSeconds,
                                                         const boost::optional<std::string>& resourceVersion,
                                                         const OnWatchUpdateHandler& onWatchUpdateHandler,
                                                         const http::ErrorHandler& onError)
{
   std::string uri = "api/v1/namespaces/" + kubernetesNamespace_ + "/services?watch=true";
   return watch(uri, serviceWatchTimeoutSeconds, resourceVersion, onWatchUpdateHandler, onError);
}

KubernetesApi::StreamHandle KubernetesApi::watchPodLogs(const std::string& podName,
                                                        const OnLogOutputHandler& onLogOutput,
                                                        const http::ErrorHandler& onError)
{
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("GET");
   pClient->request().setUri(createApiUri("api/v1/namespaces/" + kubernetesNamespace_ +
                                          "/pods/" + podName + "/log?follow=true"));
   boost::weak_ptr<http::IAsyncClient> weak(pClient);

   pClient->execute(
    [=](const http::Response& response)
    {
       if (response.statusCode() == http::status::Ok)
       {
          // Kubernetes did not need to chunk the log output
          // simply send it all at once
          onLogOutput(response.body());

          // signify end of stream
          onLogOutput(std::string());

          return;
       }

       onError(systemError(boost::system::errc::protocol_error,
                           "watchPodLogs: received non-streaming response: " +
                              response.statusMessage() + " - " + response.body(),
                            ERROR_LOCATION));
       return;
    },
    onError,
    [=](const http::Response& response, const std::string& chunk)
    {
       util::debugLog([&]() { return "Received watchPodLogs chunk: " + chunk; });

       onLogOutput(chunk);

       return true;
    });

   return boost::make_shared<StreamHandleImpl>(pClient);
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
