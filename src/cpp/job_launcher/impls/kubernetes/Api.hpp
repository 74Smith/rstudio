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

#include <shared_core/FilePath.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <shared_core/json/Json.hpp>

#include <impls/ApiBase.hpp>
#include <impls/JobPruner.hpp>

#include <launcher/plugins/PluginRequest.hpp>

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

class Api : public ApiBase
{
public:
   Api(const std::string& apiUrl,
       const std::string& authToken,
       const std::string& kubernetesNamespace,
       bool verifySslCerts,
       const std::string& certificateAuthority,
       unsigned int fetchLimit,
       unsigned int watchTimeoutSeconds,
       const boost::posix_time::time_duration& jobExpirationTime,
       const boost::posix_time::time_duration& jobPruneCheckTime,
       const boost::shared_ptr<UserProfiles>& pProfiles,
       boost::shared_ptr<IFrameworkCommunicator> comms);

   virtual ~Api() {}
   virtual core::Error init();

protected:
   virtual JobStatusNotifierPtr createJobStatusNotifier() override;
   virtual JobRepositoryPtr createJobRepository() override;

   // request handler impls
   virtual void getClusterInfo(const boost::shared_ptr<ClusterInfoRequest>& request) override;

   virtual void submitJob(const boost::shared_ptr<SubmitJobRequest>& request,
                          JobPtr pJob) override;

   virtual void controlJob(const boost::shared_ptr<JobControlRequest>& request,
                           const JobPtr& pJob) override;

   virtual boost::shared_ptr<OutputStream>
   createJobOutputStream(const boost::shared_ptr<JobOutputRequest>& request,
                         const JobPtr& pJob) override;

   virtual boost::shared_ptr<ResourceUtilizationStream>
   createJobResourceUtilizationStream(const boost::shared_ptr<JobResourceUtilizationRequest>& request,
                                      const JobPtr& pJob);

   virtual void getJobNetwork(const boost::shared_ptr<JobNetworkRequest>& request,
                              const JobPtr& pJob) override;

private:
   KubernetesApiPtr kubernetesApi_;
   KubernetesJobStatusWatcherPtr kubernetesJobStatusWatcher_;
   JobPrunerPtr jobPruner_;

   unsigned int watchTimeoutSeconds_;
   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;
   boost::shared_ptr<UserProfiles> userProfiles_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;

   boost::mutex subscriptionMutex_;
   std::map<std::string, JobStatusNotifier::SubscriptionHandle> subscriptionHandles_;

   void saveJobSubscriptionHandle(const std::string& key,
                                  const JobStatusNotifier::SubscriptionHandle& subscription);
   void removeJobSubscriptionHandle(const std::string& key);

   typedef boost::shared_ptr<Api> SharedThis;

   core::Error bootstrap();

   KubernetesJobRepositoryPtr jobRepository() const;
};

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_KUBERNETES_API_HPP
