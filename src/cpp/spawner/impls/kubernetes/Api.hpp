/*
 * Api.hpp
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

#ifndef SPAWNER_IMPLS_KUBERNETES_API_HPP
#define SPAWNER_IMPLS_KUBERNETES_API_HPP

#include <map>

#include <boost/enable_shared_from_this.hpp>

#include <core/FilePath.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/json/Json.hpp>

#include <impls/ApiBase.hpp>
#include <impls/FrameworkCommunicator.hpp>
#include <impls/Job.hpp>
#include <impls/JobStatusNotifier.hpp>
#include <impls/JobStatusStream.hpp>
#include <impls/OutputStream.hpp>
#include <impls/ResourceUtilizationStream.hpp>
#include <spawner/plugins/PluginRequest.hpp>

#include "Constants.hpp"
#include "JobRepository.hpp"
#include "KubernetesApi.hpp"
#include "KubernetesJobStatusWatcher.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

using namespace plugins;

class Api : public ApiBase,
            public boost::enable_shared_from_this<Api>
{
public:
   Api(const std::string& apiUrl,
       const std::string& authToken,
       const core::FilePath& scratchPath,
       const boost::posix_time::time_duration& jobExpirationTime,
       const boost::posix_time::time_duration& jobPruneCheckTime,
       boost::shared_ptr<IFrameworkCommunicator> comms);

   virtual core::Error init();

protected:

   // request handler impls
   virtual void getClusterInfo(uint64_t requestId);

   virtual void submitJob(uint64_t requestId,
                          JobPtr pJob);


   virtual void getJobState(uint64_t requestId,
                            const std::string& user,
                            const std::string& jobId,
                            const boost::posix_time::ptime& startTime,
                            const boost::posix_time::ptime& endTime,
                            const boost::optional<std::string>& optionalStatus,
                            const boost::optional<std::vector<std::string> >& optionalTags);

   virtual void startJobStatusStream(uint64_t requestId,
                                     const std::string& username,
                                     const std::string& jobId);

   virtual void cancelJobStatusStream(uint64_t requestId,
                                      const std::string& jobId);

   /*
   virtual void controlJob(uint64_t requestId,
                           const std::string& username,
                           const std::string& jobId,
                           int operation);

   virtual void startJobOutputStream(uint64_t requestId,
                                     const std::string& username,
                                     const std::string& jobId,
                                     int outputType);

   virtual void cancelJobOutputStream(uint64_t requestId,
                                      const std::string& jobId);
   */

   virtual void startJobResourceUtilizationStream(uint64_t requestId,
                                                  const std::string& username,
                                                  const std::string& jobId);

   virtual void cancelJobResourceUtilizationStream(uint64_t requestId,
                                                   const std::string& jobId);

   virtual void getJobNetwork(uint64_t requestId,
                              const std::string& username,
                              const std::string& jobId);

private:
   KubernetesApiPtr kubernetesApi_;
   KubernetesJobStatusWatcherPtr kubernetesJobStatusWatcher_;

   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;

   boost::shared_ptr<boost::asio::deadline_timer> pruneTimer_;

   JobStatusNotifierPtr notifier_;
   boost::shared_ptr<JobStatusStream> jobStatusStream_;

   JobRepositoryPtr jobRepository_;

   boost::mutex subscriptionMutex_;
   std::map<std::string, JobStatusNotifier::SubscriptionHandle> subscriptionHandles_;

   typedef std::map<std::string, boost::shared_ptr<ResourceUtilizationStream> > ResourceUtilizationStreamMap;
   ResourceUtilizationStreamMap resourceStreams_;
   boost::shared_mutex resourceStreamsMutex_;

   void saveJobSubscriptionHandle(const std::string& key,
                                  const JobStatusNotifier::SubscriptionHandle& subscription);
   void removeJobSubscriptionHandle(const std::string& key);

   typedef boost::shared_ptr<Api> SharedThis;

   core::Error bootstrap();

   void restartPruneTimer();
   void pruneExpiredJobs();
   static void onPruneTimerCallback(const boost::weak_ptr<Api>& instance,
                                    const boost::system::error_code& ec);
   void onPruneTimer();

   bool authUserForJob(uint64_t requestId, const std::string& username,
                       const std::string& jobId, JobPtr* ppJob);

   static void onJobStatusDataCallback(const boost::weak_ptr<Api>& weak,
                                       const std::vector<plugins::StreamSequence>& sequences,
                                       core::json::Object& object);

   void onJobStatusData(const std::vector<plugins::StreamSequence>& sequences,
                        core::json::Object& object);

   static void onResourceDataCallback(const boost::weak_ptr<Api>& weak,
                                      uint64_t requestId,
                                      const std::string& jobId,
                                      const std::vector<plugins::StreamSequence>& sequences,
                                      core::json::Object& object, bool complete);

   void onResourceData(uint64_t requestId, const std::string& jobId,
                       const std::vector<StreamSequence>& sequences,
                       core::json::Object &object, bool complete);

   template <typename T>
   std::string getStreamKey(uint64_t requestId, const std::string& jobId);
};

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_KUBERNETES_API_HPP
