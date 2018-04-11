/*
 * Api.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_IMPLS_LOCAL_API_HPP
#define SPAWNER_IMPLS_LOCAL_API_HPP

#include <map>

#include <boost/enable_shared_from_this.hpp>

#include <core/FilePath.hpp>
#include <core/system/PosixProcess.hpp>

#include <impls/ApiBase.hpp>

#include "Constants.hpp"
#include "FileUtils.hpp"
#include "LocalOutputStream.hpp"
#include "LocalResourceUtilizationStream.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace plugins;

class Api : public ApiBase
{
public:
   Api(const core::FilePath& scratchPath,
       bool saveUnspecifiedOutput,
       const boost::posix_time::time_duration& jobExpirationTime,
       const boost::posix_time::time_duration& jobPruneCheckTime,
       boost::shared_ptr<IFrameworkCommunicator> comms,
       core::system::AsioProcessSupervisor& supervisor);

   virtual ~Api() {}
   virtual core::Error init();

   size_t numJobs() const;

protected:
   virtual JobStatusNotifierPtr createJobStatusNotifier();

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

   virtual void controlJob(uint64_t requestId,
                           const std::string& username,
                           const std::string& jobId,
                           int operation);

   virtual boost::shared_ptr<OutputStream>
   createJobOutputStream(uint64_t requestId,
                         int outputType,
                         const JobPtr& pJob);

   virtual boost::shared_ptr<ResourceUtilizationStream>
   createJobResourceUtilizationStream(uint64_t requestId,
                                      const JobPtr& pJob);

   virtual void getJobNetwork(uint64_t requestId,
                              const std::string& username,
                              const std::string& jobId);

   virtual bool authUserForJob(uint64_t requestId,
                               const std::string& username,
                               const std::string& jobId,
                               JobPtr* ppJob);

private:
   FileUtils fileUtils_;
   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;
   core::system::AsioProcessSupervisor& supervisor_;

   // mutex is mutable because we have some const operations that acquire the lock in shared mode
   // this technically means the mutex is not const, but we deem this an acceptable semantic
   mutable boost::shared_mutex jobsMutex_;

   typedef std::map<std::string, JobPtr> JobMap;
   JobMap jobs_;

   boost::shared_ptr<boost::asio::deadline_timer> pruneTimer_;

   // cached network info (so we don't need to look it up every time a new job is submitted
   // or when a network request comes in)
   std::string hostname_;
   std::vector<std::string> ipAddresses_;

   core::Error populateHost();
   core::Error populateIpAddresses();

   void saveJob(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob, bool persist = true);

   core::Error bootstrap();

   void restartPruneTimer();
   void pruneExpiredJobs();
   static void onPruneTimerCallback(const boost::weak_ptr<Api>& instance,
                                    const boost::system::error_code& ec);
   void onPruneTimer();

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
};

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_API_HPP
