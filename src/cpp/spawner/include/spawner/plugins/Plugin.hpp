/*
 * Plugin.hpp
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

#ifndef SPAWNER_PLUGINS_PLUGIN_HPP
#define SPAWNER_PLUGINS_PLUGIN_HPP

#include <boost/asio/deadline_timer.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/signal.hpp>
#include <boost/thread/condition_variable.hpp>
#include <boost/thread/mutex.hpp>

#include <core/Error.hpp>
#include <core/system/ChildProcess.hpp>

#include <spawner/Cluster.hpp>
#include <spawner/plugins/PluginMessageHandler.hpp>
#include <spawner/plugins/PluginResponse.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

class Plugin;
class PluginRequest;
class PluginResponse;

typedef boost::function<void(const PluginResponse&)> PluginResponseHandler;
typedef boost::function<void()> PluginEventHandler;
typedef boost::function<void(const core::Error&)> PluginErrorHandler;

struct PluginCallbacks
{
   boost::function<void(boost::shared_ptr<PluginResponse>)> onResponse;
   boost::function<void(int)> onExit;
   boost::function<void(const core::Error&)> onError;
   boost::function<void()> onMissedHeartbeats;
};

// represents a plugin that provides the actual cluster-specific job spawning implementation
// more specifically, this class handles communication with the actual plugin exe
class Plugin
{
public:
   // initializes the plugin with the io_service it should use to post work
   // and the information obtained from a cluster object
   Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
          const PluginCallbacks& callbacks);

   virtual ~Plugin() {}

   // starts plugin executable and begins communication
   core::Error start();

   // stops the plugin executable and makes this object safe for destruction
   core::Error stop();

   // asynchronously sends a request to the plugin executable
   void sendRequest(const PluginRequest& request);

   // constants
   const int BOOTSTRAP_TIMEOUT_SECONDS = 120;
   const int HEARTBEAT_INTERVAL_SECONDS = 30;
   const int MAX_MISSED_HEARTBEATS = 3;

private:
   // member variables
   boost::asio::io_service& ioService_;
   boost::shared_ptr<Cluster> cluster_;
   boost::shared_ptr<core::system::AsioAsyncChildProcess> childProcess_;
   PluginCallbacks callbacks_;
   PluginMessageHandler messageHandler_;

   // used for write synchronization to ensure no writes are interleaved
   // and to ensure all threads see up-to-date message data
   boost::mutex mutex_;

   // variables to track if we are finished bootstrapping
   boost::condition_variable bootstrapSignal_;
   bool bootstrapped_;
   boost::shared_ptr<PluginResponse> clusterInfo_;

   // heartbeat tracking
   int missedHeartbeats_;
   boost::posix_time::ptime lastSentHeartbeatTime_;
   boost::posix_time::ptime lastReceivedHeartbeatTime_;
   boost::shared_ptr<boost::asio::deadline_timer> heartbeatTimer_;

   // internal callbacks
   void onExit(int exitCode);
   void onStdout(const std::string& output);
   void parseMessage(const std::string& message);
   void handleClusterInfo(const boost::shared_ptr<PluginResponse>& pInfo);
   void onHeartbeatTimer(boost::system::error_code ec);

   // private methods
   core::Error launchChildProcess(const std::string& exePath);
   core::Error bootstrap();
   void startHeartbeating();

};

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_PLUGINS_PLUGIN_HPP

