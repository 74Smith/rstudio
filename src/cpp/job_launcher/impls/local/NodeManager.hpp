/*
 * NodeManager.hpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_NODE_MANAGER_HPP
#define LAUNCHER_IMPLS_NODE_MANAGER_HPP

#include <list>

#include <boost/asio.hpp>
#include <boost/enable_shared_from_this.hpp>

#include <shared_core/Error.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/system/FileMonitor.hpp>

#include <impls/JobRepository.hpp>
#include <impls/JobStatusNotifier.hpp>

#include "FileUtils.hpp"
#include "NetworkStateListener.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

class NodeManager : public boost::enable_shared_from_this<NodeManager>
{
public:
   NodeManager(boost::asio::io_service& ioService,
               FileUtils& fileUtils,
               const std::string& hostname,
               const boost::posix_time::time_duration& nodeConnectionTimeout);
   virtual ~NodeManager() {}

   core::Error init(const JobRepositoryPtr& jobRepository,
                    const JobStatusNotifierPtr& notifier);

   std::vector<std::string> nodeAddresses(const std::string& host);

   void connectToNode(const std::string& node,
                      const std::string& uri,
                      const std::string& username,
                      const core::http::ResponseHandler& onResponse,
                      const core::http::ErrorHandler& onError,
                      const core::http::ChunkHandler& onChunk);

   void connectToNode(const std::string& node,
                      const std::string& uri,
                      const std::string& username,
                      const core::json::Object& postData,
                      const core::http::ResponseHandler& onResponse,
                      const core::http::ErrorHandler& onError,
                      const core::http::ChunkHandler& onChunk);

   boost::asio::io_service& ioService() const { return ioService_; }

private:
   boost::asio::io_service& ioService_;
   FileUtils& fileUtils_;

   JobRepositoryPtr jobRepository_;
   JobStatusNotifierPtr notifier_;

   // timer which periodically checks for file monitor events
   boost::shared_ptr<boost::asio::deadline_timer> fileMonitorCheckTimer_;
   boost::optional<core::system::file_monitor::Handle> addrsHandle_;
   boost::mutex mutex_;

   // cached network info (so we don't need to look it up every time a new job is submitted
   // or when a network request comes in)
   std::string hostname_;
   std::map<std::string, std::list<std::string>> ipAddresses_;
   boost::shared_ptr<NetworkStateListener> networkStateListener_;

   boost::posix_time::time_duration nodeConnectionTimeout_;

   struct ConnectionState
   {
      std::list<std::string> addresses;
      std::string node;
      std::string uri;
      std::string username;
      core::json::Object postData;
      core::http::ResponseHandler onResponse;
      core::http::ErrorHandler onError;
      core::http::ChunkHandler onChunk;
      boost::weak_ptr<core::http::IAsyncClient> client;
   };

   std::uintmax_t connectionId_;
   std::map<std::string, std::uintmax_t> nodeDownloads_;
   std::map<std::string, boost::weak_ptr<ConnectionState>> nodeStreams_;

   core::Error populateIpAddresses();

   void registerFileMonitor();

   static void pollFileMonitorCallback(const boost::weak_ptr<NodeManager>& weak,
                                       const boost::system::error_code& ec = boost::system::error_code());
   void pollFileMonitor(const boost::system::error_code& ec = boost::system::error_code());

   static void onFileMonitorRegisteredCallback(const boost::weak_ptr<NodeManager>& weak,
                                               core::system::file_monitor::Handle handle,
                                               const tree<core::FileInfo>& files);
   void onFileMonitorRegistered(core::system::file_monitor::Handle handle,
                                const tree<core::FileInfo>& files);

   static void onFileMonitorErrorCallback(const boost::weak_ptr<NodeManager>& weak,
                                          const core::Error& error);
   void onFileMonitorError(const core::Error& error);

   static void onFilesChangedCallback(const boost::weak_ptr<NodeManager>& weak,
                                      const std::vector<core::system::FileChangeEvent>& events);
   void onFilesChanged(const std::vector<core::system::FileChangeEvent>& events);

   void updateNetworkFromFile(const core::FilePath& file,
                              bool removed = false);

   void fetchNodeJobState(const boost::unique_lock<boost::mutex>& lock,
                          const std::string& node);

   std::uintmax_t incrementConnectionId(const boost::unique_lock<boost::mutex>& lock,
                                        const std::string& node,
                                        bool saveId);

   std::uintmax_t currentNodeDownloadId(const boost::unique_lock<boost::mutex>& lock,
                                        const std::string& node);

   void stopNodeStream(const boost::unique_lock<boost::mutex>& lock,
                       const std::string& node);

   void startJobStatusStream(const std::string& node);

   static void onJobStatusStreamErrorCallback(const boost::weak_ptr<NodeManager>& weak,
                                              const core::Error& error,
                                              const std::string& node);

   void onJobStatusStreamError(const core::Error& error,
                               const std::string& node);

   static bool onJobStatusStreamChunkCallback(const boost::weak_ptr<NodeManager>& weak,
                                              const core::http::Response& response,
                                              const std::string& chunk,
                                              const std::string& node);

   bool onJobStatusStreamChunk(const core::http::Response& response,
                               const std::string& chunk,
                               const std::string& node);

   void getJob(const std::string& node,
               const std::string& jobId);

   static void onGetJobResponseCallback(const boost::weak_ptr<NodeManager>& weak,
                                        const core::http::Response& response,
                                        const std::string& node,
                                        std::uintmax_t connectionId,
                                        const std::string& jobId);

   void onGetJobResponse(const core::http::Response& response,
                         const std::string& node,
                         std::uintmax_t connectionId,
                         const std::string& jobId);

   static void onGetJobErrorCallback(const boost::weak_ptr<NodeManager>& weak,
                                     const core::Error& error,
                                     const std::string& node,
                                     std::uintmax_t connectionId,
                                     const std::string& jobId);

   void onGetJobError(const core::Error& error,
                      const std::string& node,
                      std::uintmax_t connectionId,
                      const std::string& jobId);

   static void onNetworkStateChangedCallback(const boost::weak_ptr<NodeManager>& weak);
   void onNetworkStateChanged();

   void connectToNextAddress(const boost::shared_ptr<ConnectionState>& state);

   static void onConnectionErrorCallback(const boost::weak_ptr<NodeManager>& weak,
                                         const core::Error& error,
                                         const boost::shared_ptr<ConnectionState>& state);

   void onConnectionError(const core::Error& error,
                          const boost::shared_ptr<ConnectionState>& state);

   std::string createLauncherAuthCookie(const std::string& username,
                                        const core::http::Request& request);
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_NODE_MANAGER_HPP
