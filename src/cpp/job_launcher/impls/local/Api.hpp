/*
 * Api.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_LOCAL_API_HPP
#define LAUNCHER_IMPLS_LOCAL_API_HPP

#include <map>

#include <boost/enable_shared_from_this.hpp>

#include <shared_core/FilePath.hpp>
#include <core/collection/Tree.hpp>
#include <core/system/PosixProcess.hpp>

#include <impls/ApiBase.hpp>
#include <impls/JobPruner.hpp>
#include <impls/ResourceUtilizationStream.hpp>

#include <launcher/plugins/PluginRequest.hpp>

#include "FileUtils.hpp"
#include "NetworkStateListener.hpp"
#include "NodeManager.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace plugins;

class Api : public ApiBase
{
public:
   Api(const std::string& hostname,
       const core::FilePath& scratchPath,
       bool saveUnspecifiedOutput,
       const boost::posix_time::time_duration& jobExpirationTime,
       const boost::posix_time::time_duration& jobPruneCheckTime,
       boost::shared_ptr<IFrameworkCommunicator> comms,
       core::system::AsioProcessSupervisor& supervisor,
       const boost::posix_time::time_duration& nodeConnectionTimeout = boost::posix_time::pos_infin);

   virtual ~Api();
   virtual core::Error init();

   size_t numJobs() const;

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
                                      const JobPtr& pJob) override;

   virtual void getJobNetwork(const boost::shared_ptr<JobNetworkRequest>& request,
                              const JobPtr& pJob) override;

private:
   typedef boost::shared_ptr<Api> SharedThis;

   boost::shared_ptr<IFrameworkCommunicator> comms_;
   FileUtils fileUtils_;
   boost::shared_ptr<NodeManager> nodeManager_;
   std::string hostname_;

   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;

   core::system::AsioProcessSupervisor& supervisor_;

   JobPrunerPtr jobPruner_;

   core::Error bootstrap();

   void startProcessWatchTimer(const JobPtr& pJob,
                               int count = 0);
   static void onProcessWatchTimerCallback(const boost::weak_ptr<Api>& weak,
                                           const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                                           int count,
                                           const boost::system::error_code& ec,
                                           const boost::weak_ptr<Job>& pWeakJob);
   void onProcessWatchTimer(const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                            int count,
                            const JobPtr& pJob);

   void setLastUpdateTime(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob);

   void saveJob(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob, bool persist = true);

   static void onProxiedJobControlErrorCallback(const boost::weak_ptr<Api>& weak,
                                                const core::Error& error,
                                                uint64_t requestId,
                                                const std::string& jobId,
                                                const std::string& uri);

   void onProxiedJobControlError(const core::Error& error,
                                 uint64_t requestId,
                                 const std::string& jobId,
                                 const std::string& uri);

   static void onProxiedJobControlResponseCallback(const boost::weak_ptr<Api>& weak,
                                                   const core::http::Response& response,
                                                   uint64_t requestId,
                                                   const std::string& jobId,
                                                   const std::string& uri);

   void onProxiedJobControlResponse(const core::http::Response& response,
                                    uint64_t requestId,
                                    const std::string& jobId,
                                    const std::string& uri);
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_LOCAL_API_HPP
