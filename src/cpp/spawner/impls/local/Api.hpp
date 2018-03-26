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
#include <impls/FrameworkCommunicator.hpp>
#include <impls/Job.hpp>
#include <spawner/plugins/PluginRequest.hpp>

#include "Constants.hpp"
#include "FileUtils.hpp"
#include "JobStatusNotifier.hpp"
#include "JobStatusStream.hpp"
#include "OutputStream.hpp"
#include "ResourceUtilizationStream.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace plugins;

class Api : public ApiBase,
            public boost::enable_shared_from_this<Api>
{
public:
   Api(const core::FilePath& scratchPath,
       bool saveUnspecifiedOutput,
       const boost::posix_time::time_duration& jobExpirationTime,
       const boost::posix_time::time_duration& jobPruneCheckTime,
       boost::shared_ptr<IFrameworkCommunicator> comms,
       core::system::AsioProcessSupervisor& supervisor);

   virtual core::Error init();

   size_t numJobs() const;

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

   virtual void startJobResourceUtilizationStream(uint64_t requestId,
                                                  const std::string& username,
                                                  const std::string& jobId);

   virtual void cancelJobResourceUtilizationStream(uint64_t requestId,
                                                   const std::string& jobId);

   virtual void getJobNetwork(uint64_t requestId,
                              const std::string& username,
                              const std::string& jobId);

private:
   FileUtils fileUtils_;
   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;
   core::system::AsioProcessSupervisor& supervisor_;

   boost::shared_ptr<JobStatusNotifier> notifier_;

   // mutex is mutable because we have some const operations that acquire the lock in shared mode
   // this technically means the mutex is not const, but we deem this an acceptable semantic
   mutable boost::shared_mutex jobsMutex_;

   typedef std::map<std::string, JobPtr> JobMap;
   JobMap jobs_;

   boost::shared_ptr<JobStatusStream> jobStatusStream_;

   typedef std::map<std::string, boost::shared_ptr<ResourceUtilizationStream> > ResourceUtilizationStreamMap;
   ResourceUtilizationStreamMap resourceStreams_;
   boost::shared_mutex resourceStreamsMutex_;

   typedef std::map<std::string, boost::shared_ptr<OutputStream> > OutputStreamMap;
   OutputStreamMap outputStreams_;
   std::map<std::string, boost::shared_ptr<JobStatusNotifier::SubscriptionHandle> > outputStreamHandles_;
   boost::shared_mutex outputStreamsMutex_;

   boost::shared_ptr<boost::asio::deadline_timer> pruneTimer_;

   // cached network info (so we don't need to look it up every time a new job is submitted
   // or when a network request comes in)
   std::string hostname_;
   std::vector<std::string> ipAddresses_;

   core::Error populateHost();
   core::Error populateIpAddresses();

   template <typename T>
   void cancelStream(uint64_t requestId, const std::string& jobId,
                     boost::shared_mutex& streamMutex, std::map<std::string, boost::shared_ptr<T>>& streamMap);

   template <typename T>
   void logStreamFree(const std::string& jobId);

   template <typename T>
   std::string getStreamKey(uint64_t requestId, const std::string& jobId);

   bool authUserForJob(uint64_t requestId, const std::string& username, const std::string& jobId, JobPtr* ppJob);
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

   std::string generateId() const;

   void setLastUpdateTime(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob);

   // error helpers
   void sendJobNotRunningError(uint64_t requestId);
   void sendJobOutputNotFoundError(uint64_t requestId);

   // stream data handler endpoints
   static void onJobStatusDataCallback(const boost::weak_ptr<Api>& weak,
                                       const std::vector<plugins::StreamSequence>& sequences,
                                       core::json::Object& object);
   void onJobStatusData(const std::vector<plugins::StreamSequence>&sequences,
                        core::json::Object& object);
   static void onResourceDataCallback(const boost::weak_ptr<Api>& weak,
                                      uint64_t requestId,
                                      const std::string& jobId,
                                      const std::vector<plugins::StreamSequence>& sequences,
                                      core::json::Object& object, bool complete);
   void onResourceData(uint64_t requestId, const std::string& jobId,
                       const std::vector<plugins::StreamSequence>&sequences,
                       core::json::Object& object, bool complete);
   static void onOutputDataCallback(boost::weak_ptr<Api> weak, uint64_t requestId,
                                    const std::string& jobId, core::json::Object& outputObj, bool complete);
   void onOutputData(uint64_t requestId, const std::string& jobId,
                     core::json::Object& outputObj, bool complete);
   static void onOutputErrorCallback(boost::weak_ptr<Api> weak, uint64_t requestId);
};

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_API_HPP
