/*
 * KubernetesApi.hpp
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

#ifndef RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_API_HPP
#define RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_API_HPP

#include <boost/asio.hpp>
#include <boost/function.hpp>

#include <shared_core/Error.hpp>
#include <core/http/AsyncClient.hpp>
#include <shared_core/json/Json.hpp>

#include <impls/Job.hpp>

#include "WebsocketClient.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

typedef boost::function<void(const core::json::Object&)> GetResourceHandler;
typedef boost::function<void(const core::json::Array&)> GetCollectionHandler;
typedef boost::function<void(const core::json::Object&)> CreateResourceHandler;
typedef boost::function<void()> ActionCompleteHandler;
typedef boost::function<void()> DeleteHandler;
typedef boost::function<void(const core::json::Object& obj)> OnWatchUpdateHandler;
typedef boost::function<void(const std::string& log)> OnLogOutputHandler;

class KubernetesApi : public boost::enable_shared_from_this<KubernetesApi>
{
public:
   KubernetesApi(boost::asio::io_service& ioService,
                 const std::string& baseUrl,
                 const std::string& authToken,
                 const std::string& kubernetesNamespace,
                 bool verifySslCerts,
                 const std::string& certificateAuthority,
                 unsigned int collectionFetchLimit);

   core::Error initialize();

   boost::asio::io_service& ioService() { return ioService_; }

   void getNodes(const GetCollectionHandler& onGetNodes,
                 const core::http::ErrorHandler& onError);

   void getJob(const std::string& jobName,
               const GetResourceHandler& onGetJob,
               const core::http::ErrorHandler& onError);

   void getJobs(const GetCollectionHandler& onGetJobs,
                const core::http::ErrorHandler& onError);

   void getJobsSync(const GetCollectionHandler& onGetJobs,
                    const core::http::ErrorHandler& onError);

   void createJob(const core::json::Object& kubernetesJob,
                  const CreateResourceHandler& onJobCreated,
                  const core::http::ErrorHandler& onError);

   void getServices(const GetCollectionHandler& onGetServices,
                    const core::http::ErrorHandler& onError);

   void getServicesSync(const GetCollectionHandler& onGetServices,
                        const core::http::ErrorHandler& onError);

   void getJobService(const std::string& jobName,
                      const GetResourceHandler& onGetService,
                      const core::http::ErrorHandler& onError);

   void getJobServiceSync(const std::string& jobName,
                          const GetResourceHandler& onGetService,
                          const core::http::ErrorHandler& onError);

   void createService(const core::json::Object& kubernetesService,
                      const CreateResourceHandler& onServiceCreated,
                      const core::http::ErrorHandler& onError);

   void fullyDeleteJob(const std::string& jobName,
                       const DeleteHandler& onJobFullyDeleted,
                       const core::http::ErrorHandler& onError);

   void deleteJob(const std::string& jobName,
                  const DeleteHandler& onJobDeleted,
                  const core::http::ErrorHandler& onError);

   void deletePod(const std::string& podName,
                  const DeleteHandler& onPodDeleted,
                  const core::http::ErrorHandler& onError);

   void deleteService(const std::string& serviceName,
                      const DeleteHandler& onServiceDeleted,
                      const core::http::ErrorHandler& onError);

   void getPods(const GetCollectionHandler& onGetPods,
                const core::http::ErrorHandler& onError);

   void getPodsSync(const GetCollectionHandler& onGetPods,
                    const core::http::ErrorHandler& onError);

   void getJobPods(const std::string& jobName,
                   const GetCollectionHandler& onGetPods,
                   const core::http::ErrorHandler& onError);

   void getJobPodsSync(const std::string& jobName,
                       const GetCollectionHandler& onGetPods,
                       const core::http::ErrorHandler& onError);

   void deleteJobPods(const std::string& jobName,
                      const DeleteHandler& onPodsDeleted,
                      const core::http::ErrorHandler& onError);

   void deleteJobService(const std::string& jobName,
                         const DeleteHandler& onServiceDeleted,
                         const core::http::ErrorHandler& onError);

   void getPodMetrics(const std::string& podName,
                      const GetResourceHandler& onPodMetrics,
                      const core::http::ErrorHandler& onError);

   void writeStdinToPod(const std::string& podName,
                        const std::string& stdin,
                        const ActionCompleteHandler& onComplete,
                        const core::http::ErrorHandler& onError);

   void writeStdinToJob(const std::string& jobName,
                        const std::string& stdin,
                        const ActionCompleteHandler& onComplete,
                        const core::http::ErrorHandler& onError);

   void execPod(const std::string& podName,
                const std::string& commandStr,
                const ActionCompleteHandler& onComplete,
                const core::http::ErrorHandler& onError);

   class StreamHandleImpl
   {
   public:
      StreamHandleImpl(const boost::shared_ptr<core::http::IAsyncClient>& pClient);
      virtual ~StreamHandleImpl();
   private:
      boost::weak_ptr<core::http::IAsyncClient> pClient_;
   };
   typedef boost::shared_ptr<StreamHandleImpl> StreamHandle;

   StreamHandle watchPods(const boost::optional<unsigned int>& watchPodsTimeout,
                          const boost::optional<std::string>& resourceVersion,
                          const OnWatchUpdateHandler& onWatchUpdateHandler,
                          const core::http::ErrorHandler& onError);

   StreamHandle watchEvents(const boost::optional<unsigned int>& watchEventsTimeout,
                            const boost::optional<std::string>& resourceVersion,
                            const OnWatchUpdateHandler& onWatchUpdateHandler,
                            const core::http::ErrorHandler& onError);

   StreamHandle watchServices(const boost::optional<unsigned int>& watchServicesTimeout,
                              const boost::optional<std::string>& resourceVersion,
                              const OnWatchUpdateHandler& onWatchUpdateHandler,
                              const core::http::ErrorHandler& onError);

   StreamHandle watchPodLogs(const std::string& podName,
                             const OnLogOutputHandler& onLogOutput,
                             const core::http::ErrorHandler& onError);

private:
   typedef boost::shared_ptr<KubernetesApi> SharedThis;

   boost::asio::io_service& ioService_;
   std::string baseUrl_;
   std::string authToken_;
   std::string kubernetesNamespace_;
   bool verifySslCerts_;
   std::string certificateAuthority_;
   std::string protocol_;
   std::string host_;
   std::string port_;
   std::string apiBaseUri_;
   std::string fetchLimitStr_;

   boost::mutex mutex_;

   core::Error parseUrl();
   core::Error decodeCertificateAuthority();
   std::string createApiUri(const std::string& relativeUri);
   std::string createApiUrl(const std::string& relativeUri);

   boost::shared_ptr<core::http::IAsyncClient>
   createKubernetesClient();

   boost::shared_ptr<core::http::IAsyncClient>
   createKubernetesClient(boost::asio::io_service& ioService);

   boost::shared_ptr<IWebsocketClient> createWsClient(const std::string& url);

   void getJobsImpl(boost::asio::io_service& ioService,
                    const GetCollectionHandler& onGetJobs,
                    const core::http::ErrorHandler& onError);

   void getJobServiceImpl(boost::asio::io_service& ioService,
                          const std::string& jobName,
                          const GetResourceHandler& onGetService,
                          const core::http::ErrorHandler& onError);

   void getResourceImpl(boost::asio::io_service& ioService,
                        const std::string& url,
                        const GetResourceHandler& onGetResource,
                        const core::http::ErrorHandler& onError);

   void getResourceSync(const std::string& url,
                        const GetResourceHandler& onGetResource,
                        const core::http::ErrorHandler& onError);

   void getResource(const std::string& url,
                    const GetResourceHandler& onGetResource,
                    const core::http::ErrorHandler& onError);

   void getCollectionImpl(boost::asio::io_service& ioService,
                          const std::string& url,
                          const GetCollectionHandler& onGetCollection,
                          const core::http::ErrorHandler& onError);

   void getCollectionImpl(boost::asio::io_service& ioService,
                          const std::string& url,
                          const GetCollectionHandler& onGetCollection,
                          const core::http::ErrorHandler& onError,
                          const boost::shared_ptr<core::json::Array>& pItems,
                          const boost::shared_ptr<boost::asio::io_service::work>& pWork,
                          const std::string& continueStr);

   void getCollection(const std::string& url,
                      const GetCollectionHandler& onGetCollection,
                      const core::http::ErrorHandler& onError);

   void getCollectionSync(const std::string& url,
                          const GetCollectionHandler& onGetCollection,
                          const core::http::ErrorHandler& onError);

   void createResourceImpl(boost::asio::io_service& ioService,
                           const std::string& url,
                           const core::json::Object& resource,
                           const CreateResourceHandler& onResourceCreated,
                           const core::http::ErrorHandler& onError);

   void createResource(const std::string& url,
                       const core::json::Object& resource,
                       const CreateResourceHandler& onResourceCreated,
                       const core::http::ErrorHandler& onError);

   void createResourceSync(const std::string& url,
                          const core::json::Object& resource,
                          const CreateResourceHandler& onResourceCreated,
                          const core::http::ErrorHandler& onError);

   void deleteResourceImpl(boost::asio::io_service& ioService,
                           const std::string& url,
                           const DeleteHandler& onResourceDeleted,
                           const core::http::ErrorHandler& onError);

   void deleteResource(const std::string& url,
                       const DeleteHandler& onResourceDeleted,
                       const core::http::ErrorHandler& onError);

   void deleteResourceSync(const std::string& url,
                           const DeleteHandler& onResourceDeleted,
                           const core::http::ErrorHandler& onError);

   StreamHandle watch(const std::string& uri,
                      const boost::optional<unsigned int>& watchTimeout,
                      const boost::optional<std::string>& resourceVersion,
                      const OnWatchUpdateHandler& onWatchUpdateHandler,
                      const core::http::ErrorHandler& onError);

   template <typename T, typename R, typename ...Args>
   core::Error syncCall(R (T::*func)(boost::asio::io_service&, Args...), Args &&... args)
   {
      // create io_service that will only be run from the current thread
      boost::asio::io_service syncService;

      // invoke the method on this instance
      (this->*func)(syncService, std::forward<Args>(args)...);

      // run io_service to let io process
      boost::system::error_code ec;
      syncService.run(ec);
      if (ec)
         return core::Error(ec, ERROR_LOCATION);

      return core::Success();
   }
};

typedef boost::shared_ptr<KubernetesApi> KubernetesApiPtr;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_API_STREAM_HPP
