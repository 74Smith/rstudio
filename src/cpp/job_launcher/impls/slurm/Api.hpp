/*
 * Api.hpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#ifndef LAUNCHER_IMPLS_SLURM_API_HPP
#define LAUNCHER_IMPLS_SLURM_API_HPP

#include <boost/enable_shared_from_this.hpp>
#include <boost/date_time/posix_time/posix_time_types.hpp>

#include <shared_core/FilePath.hpp>

#include <impls/ApiBase.hpp>
#include <impls/FrameworkCommunicator.hpp>
#include <impls/JobPruner.hpp>

#include <launcher/plugins/PluginRequest.hpp>

#include "SlurmApi.hpp"
#include "SlurmJobWatcher.hpp"
#include "SlurmTimeZone.hpp"
#include "UserProfiles.hpp"

namespace rstudio {
namespace core {

namespace json {

class Array;

} // namespace json

namespace system {

class AsioAsyncChildProcess;
class AsioProcessSupervisor;
class ProcessCallbacks;
class User;

} // namespace system
} // namespace core
} // namespace rstudio

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

using namespace plugins;

class Api : public ApiBase
{
public:
   Api(core::system::AsioProcessSupervisor& supervisor,
       const boost::posix_time::time_duration& jobExpirationTime,
       const boost::posix_time::time_duration& jobPruneCheckTime,
       boost::shared_ptr<UserProfiles> pProfiles,
       boost::shared_ptr<IFrameworkCommunicator> comms);

   virtual ~Api() {}

   core::Error init() override;

protected:
   JobStatusNotifierPtr createJobStatusNotifier() override;
   JobRepositoryPtr createJobRepository() override;

   // Request handler impls
   void getClusterInfo(const boost::shared_ptr<ClusterInfoRequest>& request) override;

   void submitJob(const boost::shared_ptr<SubmitJobRequest>& request, JobPtr pJob) override;

   void controlJob(const boost::shared_ptr<JobControlRequest>& request, const JobPtr& pJob) override;

   boost::shared_ptr<OutputStream> createJobOutputStream(const boost::shared_ptr<JobOutputRequest>& request,
                                                         const JobPtr& pJob) override;

   boost::shared_ptr<ResourceUtilizationStream>
   createJobResourceUtilizationStream(const boost::shared_ptr<JobResourceUtilizationRequest>& request,
                                      const JobPtr& pJob) override;

   void getJobNetwork(const boost::shared_ptr<JobNetworkRequest>& request, const JobPtr& pJob) override;

private:
   core::json::Array getResourceLimits(const core::system::User& user);
   bool adjustResourceLimits(uint64_t requestId, const core::system::User& user, std::vector<ResourceLimit>* pLimits);

   core::system::AsioProcessSupervisor& supervisor_;
   boost::shared_ptr<UserProfiles> userProfiles_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;

   SlurmTimeZonePtr slurmTz_;
   SlurmApiPtr slurmApi_;
   SlurmJobWatcherPtr slurmJobWatcher_;

   JobPrunerPtr jobPruner_;
   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;

   core::Error bootstrap();

   typedef boost::shared_ptr<Api> SharedThis;
};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
