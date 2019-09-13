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

#include <core/FilePath.hpp>
#include <core/FileInfo.hpp>

#include <core/collection/Tree.hpp>

#include <core/system/PosixProcess.hpp>
#include <core/system/FileChangeEvent.hpp>
#include <core/system/FileMonitor.hpp>

#include <impls/ApiBase.hpp>
#include <impls/JobPruner.hpp>

#include "FileUtils.hpp"
#include "LocalResourceUtilizationStream.hpp"
#include "NetworkStateListener.hpp"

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
       core::system::AsioProcessSupervisor& supervisor);

   virtual ~Api() {}
   virtual core::Error init();

   size_t numJobs() const;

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
   typedef boost::shared_ptr<Api> SharedThis;

   FileUtils fileUtils_;
   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;
   boost::shared_ptr<IFrameworkCommunicator> comms_;
   core::system::AsioProcessSupervisor& supervisor_;

   JobPrunerPtr jobPruner_;

   // cached network info (so we don't need to look it up every time a new job is submitted
   // or when a network request comes in)
   std::string hostname_;
   std::map<std::string, std::vector<std::string>> ipAddresses_;
   boost::shared_ptr<NetworkStateListener> networkStateListener_;
   boost::mutex networkMutex_;

   boost::optional<ErrorResponse> performControlJobOperation(uint64_t requestId,
                                                             int operation,
                                                             const JobPtr& pJob);

   // timer which periodically checks for file monitor events
   boost::shared_ptr<boost::asio::deadline_timer> fileMonitorCheckTimer_;
   boost::optional<core::system::file_monitor::Handle> filesHandle_;
   boost::optional<core::system::file_monitor::Handle> commandsHandle_;
   boost::mutex monitorMutex_;

   core::Error populateHost();
   core::Error populateIpAddresses();
   core::Error bootstrap();
   void registerFileMonitor();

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

   static void pollFileMonitorCallback(const boost::weak_ptr<Api>& weak,
                                       const boost::system::error_code& ec = boost::system::error_code());
   void pollFileMonitor(const boost::system::error_code& ec = boost::system::error_code());

   static void onJobFileMonitorRegisteredCallback(const boost::weak_ptr<Api>& weak,
                                                  core::system::file_monitor::Handle handle,
                                                  const tree<core::FileInfo>& files);
   void onJobFileMonitorRegistered(core::system::file_monitor::Handle handle,
                                   const tree<core::FileInfo>& files);

   static void onJobFilesChangedCallback(const boost::weak_ptr<Api>& weak,
                                         const std::vector<core::system::FileChangeEvent>& events);
   void onJobFilesChanged(const std::vector<core::system::FileChangeEvent>& events);

   void addOrUpdateJobFromFile(const core::FilePath& file);

   static void onCommandFileMonitorRegisteredCallback(const boost::weak_ptr<Api>& weak,
                                                      core::system::file_monitor::Handle handle,
                                                      const tree<core::FileInfo>& files);
   void onCommandFileMonitorRegistered(core::system::file_monitor::Handle handle,
                                       const tree<core::FileInfo>& files);

   static void onCommandFilesChangedCallback(const boost::weak_ptr<Api>& weak,
                                             const std::vector<core::system::FileChangeEvent>& events);
   void onCommandFilesChanged(const std::vector<core::system::FileChangeEvent>& events);

   void processCommandFile(const core::FilePath& file);

   static void onNetworkStateChangedCallback(const boost::weak_ptr<Api>& weak);
   void onNetworkStateChanged();
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_LOCAL_API_HPP
