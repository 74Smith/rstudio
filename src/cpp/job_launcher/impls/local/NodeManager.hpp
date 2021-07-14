/*
 * NodeManager.hpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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
#include <core/WeakCallback.hpp>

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
               const std::string& pluginName,
               const std::string& hostname,
               const boost::posix_time::time_duration& nodeConnectionTimeout,
               const boost::posix_time::time_duration& streamIdleTimeout);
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

   // timer which periodically checks for participating nodes
   boost::shared_ptr<boost::asio::deadline_timer> nodeCheckTimer_;
   boost::mutex mutex_;

   std::string pluginName_;

   // cached network info (so we don't need to look it up every time a new job is submitted
   // or when a network request comes in)
   std::string hostname_;
   std::map<std::string, std::list<std::string>> ipAddresses_;
   boost::shared_ptr<NetworkStateListener> networkStateListener_;

   boost::posix_time::time_duration nodeConnectionTimeout_;
   boost::posix_time::time_duration streamIdleTimeout_;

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

   void updateNetworkFromFile(const core::FilePath& file);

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

   static bool onJobStatusStreamChunkCallback(const boost::weak_ptr<NodeManager>& weak,
                                              const core::http::Response& response,
                                              const std::string& chunk,
                                              const std::string& node,
                                              const boost::shared_ptr<boost::asio::deadline_timer>& idleTimer,
                                              const boost::shared_ptr<std::atomic_bool>& streamRestarted);

   bool onJobStatusStreamChunk(const core::http::Response& response,
                               const std::string& chunk,
                               const std::string& node,
                               const boost::shared_ptr<boost::asio::deadline_timer>& idleTimer,
                               const boost::shared_ptr<std::atomic_bool>& streamRestarted);

   void maybeRestartJobStatusStream(const std::string& node,
                                    const boost::shared_ptr<std::atomic_bool>& streamRestarted);

   static void onStreamIdleTimerCallback(const boost::weak_ptr<NodeManager>& weak,
                                         const boost::system::error_code& ec,
                                         const std::string& node,
                                         const boost::shared_ptr<std::atomic_bool>& streamRestarted);

   void getJob(const std::string& node,
               const std::string& jobId);



   void connectToNextAddress(const boost::shared_ptr<ConnectionState>& state);

   std::string createLauncherAuthCookie(const std::string& username,
                                        const core::http::Request& request);

   WEAK_CALLBACK_DECL(NodeManager,
                      pollForNodeChanges,
                      const boost::system::error_code&, ec);

   WEAK_CALLBACK_DECL(NodeManager,
                      onJobStatusStreamError,
                      const core::Error&, error,
                      const std::string&, node);

   WEAK_CALLBACK_DECL(NodeManager,
                      onGetJobResponse,
                      const core::http::Response&, response,
                      const std::string&, node,
                      std::uintmax_t, connectionId,
                      const std::string&, jobId,
                      const boost::posix_time::ptime&, timestamp);

   WEAK_CALLBACK_DECL(NodeManager,
                      onGetJobError,
                      const core::Error&, error,
                      const std::string&, node,
                      std::uintmax_t, connectionId,
                      const std::string&, jobId);

   WEAK_CALLBACK_DECL(NodeManager,
                      onNetworkStateChanged);

   WEAK_CALLBACK_DECL(NodeManager,
                      onConnectionError,
                      const core::Error&, error,
                      const boost::shared_ptr<ConnectionState>&, state);
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_NODE_MANAGER_HPP
