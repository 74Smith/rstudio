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

#ifndef RSTUDIO_SPAWNER_IMPLS_KUBERNETES_API_HPP
#define RSTUDIO_SPAWNER_IMPLS_KUBERNETES_API_HPP

#include <boost/asio.hpp>
#include <boost/function.hpp>

#include <core/Error.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/json/Json.hpp>

#include <impls/Job.hpp>

#include "WebsocketClient.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

typedef boost::function<void(const core::json::Object&)> GetResourceHandler;
typedef boost::function<void(const core::json::Array&)> GetCollectionHandler;
typedef boost::function<void(const core::json::Object&)> CreateResourceHandler;
typedef boost::function<void()> ActionCompleteHandler;
typedef boost::function<void()> DeleteHandler;
typedef boost::function<void(const core::json::Object& obj)> OnWatchUpdateHandler;

class KubernetesApi : public boost::enable_shared_from_this<KubernetesApi>
{
public:
   KubernetesApi(boost::asio::io_service& ioService,
                 const std::string& baseUrl,
                 const std::string& authToken);

   core::Error initialize();

   boost::asio::io_service& ioService() { return ioService_; }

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

   void getServiceForJob(const std::string& jobName,
                         const GetResourceHandler& onGetService,
                         const core::http::ErrorHandler& onError);

   void getServiceForJobSync(const std::string& jobName,
                             const GetResourceHandler& onGetService,
                             const core::http::ErrorHandler& onError);

   void createService(const core::json::Object& kubernetesService,
                      const CreateResourceHandler& onServiceCreated,
                      const core::http::ErrorHandler& onError);

   void deleteJob(const std::string& jobName,
                  const DeleteHandler& onJobDeleted,
                  const core::http::ErrorHandler& onError);

   void deletePod(const std::string& podName,
                  const DeleteHandler& onPodDeleted,
                  const core::http::ErrorHandler& onError);

   void getJobPods(const std::string& jobName,
                   const GetCollectionHandler onGetPods,
                   const core::http::ErrorHandler& onError);

   void deleteJobPods(const std::string& jobName,
                      const DeleteHandler& onPodsDeleted,
                      const core::http::ErrorHandler& onError);

   void writeStdinToPod(const std::string& podName,
                        const std::string& stdin,
                        const ActionCompleteHandler& onComplete,
                        const core::http::ErrorHandler& onError);

   void writeStdinToJob(const std::string& jobName,
                        const std::string& stdin,
                        const ActionCompleteHandler& onComplete,
                        const core::http::ErrorHandler& onError);

   class StreamHandleImpl
   {
   public:
      StreamHandleImpl(const boost::shared_ptr<core::http::IAsyncClient>& pClient);
      virtual ~StreamHandleImpl();
   private:
      boost::shared_ptr<core::http::IAsyncClient> pClient_;
   };
   typedef boost::shared_ptr<StreamHandleImpl> StreamHandle;

   StreamHandle watchPods(const OnWatchUpdateHandler& onWatchUpdateHandler,
                          const core::http::ErrorHandler& onError);

private:
   typedef boost::shared_ptr<KubernetesApi> SharedThis;

   boost::asio::io_service& ioService_;
   std::string baseUrl_;
   std::string authToken_;
   std::string protocol_;
   std::string host_;
   std::string port_;
   std::string apiBaseUri_;

   std::string chunkData_;

   core::Error parseUrl();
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

   void getServiceForJobImpl(boost::asio::io_service& ioService,
                             const std::string& jobName,
                             const GetResourceHandler& onGetService,
                             const core::http::ErrorHandler& onError);
};

typedef boost::shared_ptr<KubernetesApi> KubernetesApiPtr;

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // RSTUDIO_SPAWNER_IMPLS_KUBERNETES_API_STREAM_HPP
