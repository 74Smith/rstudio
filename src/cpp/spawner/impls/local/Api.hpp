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

#include <atomic>
#include <map>

#include <boost/enable_shared_from_this.hpp>

#include <core/FilePath.hpp>
#include <core/system/PosixProcess.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/Job.hpp>
#include <spawner/plugins/PluginRequest.hpp>

#include "Constants.hpp"
#include "OutputStream.hpp"
#include "ResourceUtilizationStream.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace plugins;

class Api : public boost::enable_shared_from_this<Api>
{
public:
   Api(const core::FilePath& scratchPath,
       bool saveUnspecifiedOutput,
       const boost::posix_time::time_duration& jobExpirationTime,
       const boost::posix_time::time_duration& jobPruneCheckTime,
       boost::shared_ptr<IFrameworkCommunicator> comms,
       core::system::AsioProcessSupervisor& supervisor);

   // gets the api ready to receive requests from the communicator
   // caller must ensure communicator is started afterwards
   core::Error init();

   size_t numJobs() const;

   // request handler impls - public for easy test accessibility
   void getClusterInfo(boost::shared_ptr<ClusterInfoRequest> request);
   void submitJob(boost::shared_ptr<SubmitJobRequest> request);
   void getJobState(boost::shared_ptr<JobStateRequest> request);
   void getJobStatus(boost::shared_ptr<JobStatusRequest> request);
   void controlJob(boost::shared_ptr<JobControlRequest> request);
   void getJobOutput(boost::shared_ptr<JobOutputRequest> request);
   void getJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request);

private:
   core::FilePath scratchPath_;
   bool saveUnspecifiedOutput_;
   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;
   core::system::AsioProcessSupervisor& supervisor_;

   core::FilePath jobsPath_;
   core::FilePath outputPath_;

   std::atomic<uint64_t> responseId_;

   // mutex is mutable because we have some const operations that acquire the lock in shared mode
   // this technically means the mutex is not const, but we deem this an acceptable semantic
   mutable boost::shared_mutex jobsMutex_;

   typedef std::map<std::string, JobPtr> JobMap;
   JobMap jobs_;

   typedef std::map<std::string, boost::shared_ptr<ResourceUtilizationStream> > ResourceUtilizationStreamMap;
   ResourceUtilizationStreamMap resourceStreams_;
   boost::shared_mutex resourceStreamsMutex_;

   typedef std::map<std::string, boost::shared_ptr<OutputStream> > OutputStreamMap;
   OutputStreamMap outputStreams_;
   boost::shared_mutex outputStreamsMutex_;

   boost::shared_ptr<boost::asio::deadline_timer> pruneTimer_;

   template <typename T>
   void cancelStream(uint64_t requestId, const std::string& jobId,
                     boost::shared_mutex& streamMutex, std::map<std::string, boost::shared_ptr<T>>& streamMap);

   template <typename T>
   void logStreamFree(const std::string& jobId);

   template <typename T>
   std::string getStreamKey(uint64_t requestId, const std::string& jobId);

   bool authUserForJob(uint64_t requestId, const std::string& username, const std::string& jobId, JobPtr* ppJob);
   core::Error createJobsDirectory();
   core::Error createOutputDirectory();
   core::Error ensureUserOutputDirectory(const std::string& username);
   core::FilePath getUserOutputDirectory(const std::string& username);

   core::Error bootstrap();
   core::Error loadJobsFromFile();

   void restartPruneTimer();
   void pruneExpiredJobs();
   static void onPruneTimerCallback(const boost::weak_ptr<Api>& instance,
                                    const boost::system::error_code& ec);
   void onPruneTimer(const boost::system::error_code& ec);

   uint64_t nextResponseId() { return responseId_.fetch_add(1) + 1; }
   std::string generateId() const;

   core::FilePath getJobFilePath(JobPtr pJob) const;
   core::FilePath getJobOutputPath(const std::string& user, const std::string& jobId,
                                   const std::string& outputPath, const std::string& suffix);
   boost::array<core::FilePath, 2> getJobOutputPaths(JobPtr pJob);

   void saveJob(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob, bool persist = true);
   void writeJobToFile(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob);
   void deleteJobFiles(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob);
   void deleteJobOutputFile(const std::string& user, const core::FilePath& outputFile);

   void setLastUpdateTime(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob);

   // error helpers
   void sendJobNotRunningError(uint64_t requestId);
   void sendJobOutputNotFoundError(uint64_t requestId);

   // stream data handler endpoints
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
