/*
 * PluginManager.hpp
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

#ifndef LAUNCHER_PLUGINS_PLUGIN_MANAGER_HPP
#define LAUNCHER_PLUGINS_PLUGIN_MANAGER_HPP

#include <atomic>
#include <map>
#include <set>
#include <tuple>

#include <boost/asio/deadline_timer.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/optional.hpp>
#include <boost/thread/shared_mutex.hpp>
#include <boost/variant.hpp>

#include <core/Error.hpp>

#include <launcher/Cluster.hpp>
#include <launcher/plugins/Plugin.hpp>
#include <launcher/plugins/PluginMessageHandler.hpp>
#include <launcher/plugins/PluginRequest.hpp>
#include <launcher/plugins/PluginResponse.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

typedef boost::function<boost::shared_ptr<Plugin>(boost::asio::io_service&,
                                                  const boost::shared_ptr<Cluster>& cluster,
                                                  PluginCallbacks callbacks)> PluginFactory;

// singleton
class PluginManager;
boost::shared_ptr<PluginManager> pluginManager();

// callback used to notify when a request has been completed
typedef boost::function<void(void)> OnCompleteHandler;

// used to cancel streams on destruction of the "stream object"
class StreamHandle
{
public:
   StreamHandle(const boost::function<void(void)>& cancelFunc);
   ~StreamHandle();

private:
   boost::function<void(void)> cancelFunc_;
};
typedef boost::shared_ptr<StreamHandle> StreamCancellationHandle;

// enacapsulates the current health status of the Plugin Manager
class Status
{
public:
   enum status
   {
      // all plugins are healthy
      Green,

      // at least one plugin is not functioning properly
      // it is either shut down or restarting
      Yellow,

      // all plugins have failed - service shutdown imminent
      Red
   };

   Status() : status_(Green) {}
   Status(int status) : status_(status) {}

   void set(int status) { status_ = status; }
   int get() const { return status_; }

   std::string toString() const
   {
      switch (status_)
      {
         case Green:
            return "Green";
            break;
         case Yellow:
            return "Yellow";
            break;
         case Red:
            return "Red";
            break;
         default:
            return "Unknown";
            break;
      }
   }

private:
   int status_;
};

// manager class that manages various plugins and forwards requests to the correct one
class PluginManager : public boost::enable_shared_from_this<PluginManager>, public boost::noncopyable
{
public:
   // initializes the plugin manager with the desired number of threads
   // and information about the clusters (plugins) it should manage
   PluginManager(unsigned int numThreads,
                 const std::vector<boost::shared_ptr<Cluster> >& clusters,
                 unsigned int requestTimeoutSeconds = DEFAULT_REQUEST_TIMEOUT_SECONDS,
                 unsigned int bootstrapTimeoutSeconds = DEFAULT_BOOTSTRAP_TIMEOUT_SECONDS,
                 unsigned int versionTimeoutSeconds = DEFAULT_VERSION_TIMEOUT_SECONDS,
                 unsigned int heartbeatIntervalSeconds = DEFAULT_HEARTBEAT_INTERVAL_SECONDS,
                 unsigned int jobExpiryHours = DEFAULT_JOB_EXPIRY_HOURS,
                 uint32_t maxMessageSize = DEFAULT_MAX_MESSAGE_SIZE,
                 boost::function<void(void)> onTotalFailure = boost::function<void(void)>());

   // initialization with the provided PluginFactory
   // as a result, no plugin parameters are required in this constructor
   // as the plugins are constructed with whatever desired parameters in the factory
   // used for testing
   PluginManager(unsigned int numThreads,
                 const std::vector<boost::shared_ptr<Cluster> >& clusters,
                 unsigned int requestTimeoutSeconds,
                 boost::function<void(void)> onTotalFailure,
                 PluginFactory factory);

   // catch-all constructor for initialization chaining
   // includes all parameters
   PluginManager(unsigned int numThreads,
                 const std::vector<boost::shared_ptr<Cluster> >& clusters,
                 unsigned int requestTimeoutSeconds,
                 unsigned int bootstrapTimeoutSeconds,
                 unsigned int versionTimeoutSeconds,
                 unsigned int heartbeatIntervalSeconds,
                 unsigned int jobExpiryHours,
                 uint32_t maxMessageSize,
                 boost::function<void(void)> onTotalFailure,
                 PluginFactory factory);

   // starts plugin manager which starts all of its plugins
   core::Error start();

   // stop the plugin manager and all of its plugins
   void stop();

   Status getCurrentStatus();

   // asynchronously sends a request to be delivered to the correct plugin
   // the PluginResponseHandler is invoked whenever a response is received
   core::Error sendRequest(const std::string& cluster, const SubmitJobRequest& request,
                           JobStateResponseHandler onResponse, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete = OnCompleteHandler());

   core::Error sendRequest(const std::string& cluster, const JobStateRequest& request,
                           JobStateResponseHandler onResponse, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete = OnCompleteHandler());

   core::Error sendRequest(const std::string& cluster, const JobStatusRequest& request,
                           StreamCancellationHandle* pCancelHandle,
                           JobStatusResponseHandler onResponse, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete = OnCompleteHandler());

   core::Error sendRequest(const std::string& cluster, const JobControlRequest& request,
                           JobControlResponseHandler onResponse, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete = OnCompleteHandler());

   core::Error sendRequest(const std::string& cluster, const JobOutputRequest& request,
                           StreamCancellationHandle* pCancelHandle,
                           JobOutputResponseHandler onResponse, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete = OnCompleteHandler());

   core::Error sendRequest(const std::string& cluster, const JobResourceUtilizationRequest& request,
                           StreamCancellationHandle* pCancelHandle,
                           JobResourceUtilizationResponseHandler onResponse, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete = OnCompleteHandler());

   core::Error sendRequest(const std::string& cluster, const JobNetworkRequest& request,
                           JobNetworkResponseHandler onResponse, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete = OnCompleteHandler());

   core::Error sendRequest(const std::string& cluster, const ClusterInfoRequest& request,
                           ClusterInfoResponseHandler onResponse, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete = OnCompleteHandler());

   static const unsigned int DEFAULT_REQUEST_TIMEOUT_SECONDS = 120;

private:
   // used to represent acceptable response handlers
   typedef boost::variant<JobStateResponseHandler, JobStatusResponseHandler, JobControlResponseHandler,
                          JobOutputResponseHandler, JobResourceUtilizationResponseHandler,
                          JobNetworkResponseHandler, ClusterInfoResponseHandler> ResponseCallback;

   // callback timers to track if a request has timed out
   typedef boost::shared_ptr<boost::asio::deadline_timer> TimerPtr;
   typedef std::map<std::string, TimerPtr> TimerMap;

   // stores callback information for a request
   struct CallbackInfo
   {
      CallbackInfo(ResponseCallback callback, ErrorResponseHandler errorCallback,
                   OnCompleteHandler onComplete, const TimerMap& requestTimers) :
         onResponse(callback), onError(errorCallback), onComplete(onComplete),
         requestTimers(requestTimers), clusterResponses(0) {}

      // notification callbacks
      ResponseCallback onResponse;
      ErrorResponseHandler onError;
      OnCompleteHandler onComplete;

      // timers and message count tracking
      TimerMap requestTimers;
      std::atomic<unsigned int> clusterResponses;

      // stream buffering/locking to ensure total ordering of stream messages
      boost::mutex streamMutex;
      typedef std::map<int, boost::shared_ptr<PluginResponse> > StreamBuffer;
      typedef std::map<std::string, int> SeqIdMap;
      SeqIdMap nextExpectedSeqIdMap;
      typedef std::map<std::string, StreamBuffer> StreamBufferMap;
      StreamBufferMap streamBufferMap;
   };

   // stores the currently available plugins
   typedef std::map<std::string, boost::shared_ptr<Plugin> > PluginMap;

   // stores ancillary state of a plugin
   struct PluginState
   {
      PluginState() : instanceCounter(0), isRestarting(false) {}

      std::atomic<int> instanceCounter;
      std::atomic<bool> isRestarting;
      std::set<uint64_t> outstandingRequests;
   };
   typedef std::map<std::string, boost::shared_ptr<PluginState> > PluginStateMap;

   // stores request callbacks
   typedef std::map<uint64_t, boost::shared_ptr<CallbackInfo> > CallbackMap;

   // thread variables
   boost::asio::io_service ioService_;
   int numThreads_;
   std::vector<boost::shared_ptr<boost::thread> > threads_;

   // cluster information
   std::vector<boost::shared_ptr<Cluster> > clusters_;
   std::map<std::string, std::set<std::string> > clusterGroups_;

   // plugin state tracking
   PluginMap plugins_;
   CallbackMap callbacks_;
   PluginStateMap pluginState_;

   // controls how many seconds to wait before a request times out
   const int REQUEST_TIMEOUT_SECONDS;

   // how long a plugin may take to properly bootstrap
   const unsigned int bootstrapTimeoutSeconds_;

   // how long a plugin may take to negotiate the version
   const unsigned int versionTimeoutSeconds_;

   const unsigned int heartbeatIntervalSeconds_;
   const unsigned int jobExpiryHours_;

   const uint32_t maxMessageSize_;

   std::atomic_bool stopping_;
   boost::function<void(void)> onTotalFailure_;

   // factory to create custom plugin objects (mainly used for testing)
   PluginFactory pluginFactory_;

   // shared_mutex to allow reader/writer lock symantics
   // this will allow readers to make forward progress and only be locked out
   // while writes to shared state are occurring
   boost::shared_mutex mutex_;

   // used to signal completion of stopping
   boost::condition_variable_any stopCondition_;

   // variable to track current health status of the plugins
   Status status_;

   // plugin events
   void onHeartbeatFailure(int instanceCounter, const boost::shared_ptr<Cluster>& cluster);
   void onError(int instanceCounter, const boost::shared_ptr<Cluster>& cluster, const core::Error& error);
   void onExit(int instanceCounter, const boost::shared_ptr<Cluster>& cluster, int exitCode);
   void onResponse(int instanceCounter, const boost::shared_ptr<Cluster>& cluster,
                   boost::shared_ptr<PluginResponse> response);

   // request timeout callback
   void onRequestTimer(const boost::system::error_code& ec, uint64_t requestId, const std::string& cluster);

   // private methods
   void runServiceThread();
   boost::shared_ptr<Plugin> createPlugin(const boost::shared_ptr<Cluster>& cluster);
   bool restartPlugin(const boost::shared_ptr<Cluster>& cluster);
   boost::shared_ptr<Plugin> getPlugin(const std::string& name);
   boost::shared_ptr<Plugin> getPlugin(const boost::shared_lock<boost::shared_mutex>& sharedLock,
                                       const std::string& name);
   void insertPlugin(const std::string& name, const boost::shared_ptr<Plugin>& plugin);
   void removePlugin(const std::string& name);
   bool hasNoPlugins();

   void insertCallbackInfo(uint64_t requestId, ResponseCallback callback, ErrorResponseHandler onError,
                           OnCompleteHandler onComplete, const std::vector<std::string>& clusters,
                           bool timeRequest);

   void removeOutstandingRequest(uint64_t requestId, const std::string& plugin);
   boost::shared_ptr<PluginManager::CallbackInfo> consumeCallbacks(uint64_t requestId);
   boost::shared_ptr<PluginManager::CallbackInfo> fetchCallbacks(uint64_t requestId);

   // private send request for best-effort sending of request with no failures
   // used for canceling streams
   void sendCancelRequest(const std::string& cluster, const PluginRequest& request);

   core::Error sendRequestImpl(const std::string& cluster, const PluginRequest& request,
                               ResponseCallback callback, ErrorResponseHandler onError,
                               OnCompleteHandler onComplete, bool timeRequest);

   // returns whether or not the request user may access the specified cluster
   bool isUserAllowedAccess(const std::string& user, const std::string& cluster);

   void cancelAllOutstandingRequests(const std::string& pluginName);
   bool instanceCounterIsCurrent(const std::string& pluginName, int instanceCounter);
   void cancelTimer(const TimerMap& timers, const std::string& plugin);
   void cancelTimers(const TimerMap& timers);
   void checkAndNotifyIfStopComplete(boost::upgrade_lock<boost::shared_mutex>& upgradeLock);
   void checkAndNotifyIfStopComplete();
   void checkAndNotifyIfStopCompleteImpl(boost::upgrade_lock<boost::shared_mutex>& upgradeLock);

   // used to correctly cast the plugin response to the registered callback type
   struct CallbackVisitor : public boost::static_visitor<>
   {
      CallbackVisitor(PluginManager& parent,
                      uint64_t requestId,
                      const boost::shared_ptr<Cluster>& cluster,
                      boost::shared_ptr<PluginResponse> response,
                      boost::shared_ptr<PluginManager::CallbackInfo> callbackInfo) :
         parent(parent), requestId(requestId), cluster(cluster), response(response),
         callbackInfo(callbackInfo) {}

      PluginManager& parent;
      uint64_t requestId;
      boost::shared_ptr<Cluster> cluster;
      boost::shared_ptr<PluginResponse> response;
      boost::shared_ptr<PluginManager::CallbackInfo> callbackInfo;

      void operator()(JobStateResponseHandler handler);
      void operator()(JobStatusResponseHandler handler);
      void operator()(JobControlResponseHandler handler);
      void operator()(JobOutputResponseHandler handler);
      void operator()(JobResourceUtilizationResponseHandler handler);
      void operator()(JobNetworkResponseHandler handler);
      void operator()(ClusterInfoResponseHandler handler);

      template<typename HandlerType, typename ResponseType>
      void handleStreamResponse(const HandlerType& handler, ResponseType response);

      template<typename HandlerType, typename ResponseType>
      ResponseType writeStreamResponse(int seqId, HandlerType& handler, ResponseType response);

      int getStreamSequence(boost::shared_ptr<MultiStreamResponse> response);
      void handleInvalidResponseError(int expectedResponseType);

   };

   friend struct CallbackVisitor;
};

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_PLUGINS_PLUGIN_MANAGER_HPP

