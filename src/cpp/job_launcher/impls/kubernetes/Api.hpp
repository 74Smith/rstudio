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

#ifndef LAUNCHER_IMPLS_KUBERNETES_API_HPP
#define LAUNCHER_IMPLS_KUBERNETES_API_HPP

#include <map>

#include <boost/enable_shared_from_this.hpp>

#include <core/FilePath.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/json/RapidJson.hpp>

#include <impls/ApiBase.hpp>

#include "Constants.hpp"
#include "KubernetesApi.hpp"
#include "KubernetesJobRepository.hpp"
#include "KubernetesJobStatusWatcher.hpp"
#include "UserProfiles.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace plugins;
namespace json = core::rapid_json;

class Api : public ApiBase
{
public:
   Api(const std::string& apiUrl,
       const std::string& authToken,
       unsigned int watchTimeoutSeconds,
       const boost::posix_time::time_duration& jobExpirationTime,
       const boost::posix_time::time_duration& jobPruneCheckTime,
       const boost::shared_ptr<UserProfiles>& pProfiles,
       boost::shared_ptr<IFrameworkCommunicator> comms);

   virtual ~Api() {}
   virtual core::Error init();

protected:
   virtual JobStatusNotifierPtr createJobStatusNotifier();
   virtual JobRepositoryPtr createJobRepository();

   // request handler impls
   virtual void getClusterInfo(uint64_t requestId,
                               const std::string& username);

   virtual void submitJob(uint64_t requestId,
                          const std::string& username,
                          JobPtr pJob);

   virtual void controlJob(uint64_t requestId,
                           int operation,
                           const JobPtr& pJob);

   virtual boost::shared_ptr<OutputStream>
   createJobOutputStream(uint64_t requestId,
                         int outputType,
                         const JobPtr& pJob);

   virtual boost::shared_ptr<ResourceUtilizationStream>
   createJobResourceUtilizationStream(uint64_t requestId,
                                      const JobPtr& pJob);

   virtual void getJobNetwork(uint64_t requestId,
                              const JobPtr& pJob);

private:
   KubernetesApiPtr kubernetesApi_;
   KubernetesJobStatusWatcherPtr kubernetesJobStatusWatcher_;

   unsigned int watchTimeoutSeconds_;
   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;
   boost::shared_ptr<UserProfiles> userProfiles_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;

   boost::shared_ptr<boost::asio::deadline_timer> pruneTimer_;

   boost::mutex subscriptionMutex_;
   std::map<std::string, JobStatusNotifier::SubscriptionHandle> subscriptionHandles_;

   bool getUserGroups(uint64_t requestId,
                      const std::string& username,
                      std::vector<core::system::group::Group>* pGroups);

   bool validateLimit(uint64_t requestId,
                      double limit,
                      const std::string& requestedLimit,
                      const std::string& limitName);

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

   KubernetesJobRepositoryPtr jobRepository() const;
};

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_KUBERNETES_API_HPP
