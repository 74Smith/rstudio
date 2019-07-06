/*
 * Plugin.hpp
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

#ifndef LAUNCHER_PLUGINS_PLUGIN_HPP
#define LAUNCHER_PLUGINS_PLUGIN_HPP

#include <atomic>

#include <boost/asio/deadline_timer.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/thread/condition_variable.hpp>
#include <boost/thread/mutex.hpp>

#include <core/BoostSignals.hpp>
#include <core/Error.hpp>
#include <core/system/PosixChildProcess.hpp>

#include <launcher/Cluster.hpp>
#include <launcher/plugins/PluginHeartbeatTimer.hpp>
#include <launcher/plugins/PluginMessageHandler.hpp>
#include <launcher/plugins/PluginResponse.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

// constants
#define DEFAULT_BOOTSTRAP_TIMEOUT_SECONDS 120
#define DEFAULT_VERSION_TIMEOUT_SECONDS 120
#define DEFAULT_JOB_EXPIRY_HOURS 24


class Plugin;
class PluginRequest;
class PluginResponse;

typedef boost::function<void(const PluginResponse&)> PluginResponseHandler;
typedef boost::function<void()> PluginEventHandler;
typedef boost::function<void(const core::Error&)> PluginErrorHandler;

// child process creation factory (primarly used for testing)
typedef boost::function<
   boost::shared_ptr<core::system::IAsioAsyncChildProcess>(boost::asio::io_service&,
                                                           const std::string& pluginPath)> ChildProcFactory;

struct PluginCallbacks
{
   boost::function<void(boost::shared_ptr<PluginResponse>)> onResponse;
   boost::function<void(int)> onExit;
   boost::function<void(const core::Error&)> onError;
   boost::function<void()> onMissedHeartbeats;
};

// represents a plugin that provides the actual cluster-specific job spawning implementation
// more specifically, this class handles communication with the actual plugin exe
class Plugin : public boost::enable_shared_from_this<Plugin>
{
public:
   // initializes the plugin with the io_service it should use to post work
   // and the information obtained from a cluster object
   Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
          const PluginCallbacks& callbacks);

   Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
          const PluginCallbacks& callbacks, unsigned int bootstrapTimeoutSeconds, unsigned int versionTimeoutSeconds,
          unsigned int heartbeatIntervalSeconds, unsigned int jobExpiryHours, uint32_t maxMessageSize);

   // initializes the plugin with timeout overrides and more fine-grained controls
   // primarily used for testing
   Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
          const PluginCallbacks& callbacks, ChildProcFactory factory, unsigned int bootstrapTimeoutSec,
          unsigned int versionTimeoutSec, unsigned int heartbeatIntervalSec, unsigned int maxMissedHeartbeats,
          unsigned int jobExpiryHours, uint32_t maxMessageSize);

   // starts plugin executable and begins communication
   core::Error start();

   // stops the plugin executable
   core::Error stop();

   // asynchronously sends a request to the plugin executable
   void sendRequest(const PluginRequest& request);

   std::string name() const;

private:
   boost::shared_ptr<core::system::IAsioAsyncChildProcess> childProcess_;
   boost::asio::io_service& ioService_;
   boost::shared_ptr<Cluster> cluster_;
   PluginCallbacks callbacks_;
   PluginMessageHandler messageHandler_;
   bool stopped_;

   // factory for creating child processes
   ChildProcFactory childProcFactory_;

   // used for write synchronization to ensure no writes are interleaved
   // and to ensure all threads see up-to-date message data
   boost::mutex mutex_;

   // variables to track if we are finished negotiating the version.
   const unsigned int VERSION_TIMEOUT_SECONDS;
   boost::condition_variable versionSignal_;
   bool versionSuccess_;
   std::atomic<bool> versionComplete_;

   // variables to track if we are finished bootstrapping
   const unsigned int BOOTSTRAP_TIMEOUT_SECONDS;
   boost::condition_variable bootstrapSignal_;
   bool bootstrapSuccess_;
   std::atomic<bool> bootstrapComplete_;

   // heartbeat tracking
   unsigned int heartbeatIntervalSec_;
   unsigned int maxMissedHeartbeats_;
   unsigned int jobExpiryHours_;
   boost::shared_ptr<PluginHeartbeatTimer> heartbeatTimer_;

   // internal callbacks
   static void onExitCallback(const boost::weak_ptr<Plugin>& instance, int exitCode);
   void onExit(int exitCode);

   static void onStdoutCallback(const boost::weak_ptr<Plugin>& instance, const std::string& output);
   void onStdout(const std::string& output);

   static void onStderrCallback(const boost::weak_ptr<Plugin>& instance, const std::string& output);
   void onStderr(const std::string& output);

   static void onSendHeartbeatTimerCallback(const boost::weak_ptr<Plugin>& instance);
   void onSendHeartbeatTimer();

   static void parseMessage(const boost::weak_ptr<Plugin>& instance, const std::string& message);
   void parseMessage(const std::string& message);

   // private methods
   core::Error negotiateVersion();
   core::Error bootstrap();
   void handleBootstrapResponse(const boost::shared_ptr<PluginResponse>& pBootstrap);
   void handleVersionResponse(const boost::shared_ptr<PluginResponse>& pVersionResp);
   std::vector<std::string> buildProcessArgs();
   boost::shared_ptr<core::system::IAsioAsyncChildProcess>
      createChildProcess(boost::asio::io_service& ioService, const std::string& exePath);
   void startHeartbeating();
   void handleError(const core::Error& error);
   void sendHeartbeat(const PluginRequest& hb);
   void sendRequestImpl(const PluginRequest& request, bool updateHearteatTime = true);
};

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_PLUGINS_PLUGIN_HPP

