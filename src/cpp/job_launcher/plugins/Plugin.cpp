/*
 * Plugin.cpp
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

#include <launcher/plugins/Plugin.hpp>

#include <boost/asio.hpp>
#include <boost/foreach.hpp>
#include <boost/system/error_code.hpp>
#include <boost/thread.hpp>

#include <core/Error.hpp>
#include <core/json/RapidJsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/Thread.hpp>

#include <launcher/ConfigConstants.hpp>
#include <launcher/LauncherConfig.hpp>
#include <launcher/LauncherVersion.hpp>
#include <launcher/plugins/PluginRequest.hpp>
#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

using namespace rstudio::core;
using namespace rstudio::core::system;
namespace json = rapid_json;

Plugin::Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
               const PluginCallbacks& callbacks) :
   Plugin(ioService, cluster, callbacks, boost::bind(&Plugin::createChildProcess, this, _1, _2),
          DEFAULT_BOOTSTRAP_TIMEOUT_SECONDS, DEFAULT_VERSION_TIMEOUT_SECONDS, DEFAULT_HEARTBEAT_INTERVAL_SECONDS,
          DEFAULT_MAX_MISSED_HEARTBEATS, DEFAULT_JOB_EXPIRY_HOURS, DEFAULT_MAX_MESSAGE_SIZE)

{
}

Plugin::Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
               const PluginCallbacks& callbacks, unsigned int bootstrapTimeoutSeconds, unsigned int versionTimeoutSeconds,
               unsigned int heartbeatIntervalSeconds, unsigned int jobExpiryHours, uint32_t maxMessageSize) :
   Plugin(ioService, cluster, callbacks, boost::bind(&Plugin::createChildProcess, this, _1, _2),
          bootstrapTimeoutSeconds, versionTimeoutSeconds, heartbeatIntervalSeconds,
          DEFAULT_MAX_MISSED_HEARTBEATS, jobExpiryHours, maxMessageSize)

{
}

Plugin::Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
               const PluginCallbacks& callbacks, ChildProcFactory factory, unsigned int bootstrapTimeoutSec,
               unsigned int versionTimeoutSec, unsigned int heartbeatIntervalSec, unsigned int maxMissedHeartbeats,
               unsigned int jobExpiryHours, uint32_t maxMessageSize) :
   ioService_(ioService),
   cluster_(cluster),
   callbacks_(callbacks),
   messageHandler_(maxMessageSize),
   stopped_(false),
   childProcFactory_(factory),
   VERSION_TIMEOUT_SECONDS(versionTimeoutSec),
   versionSuccess_(false),
   versionComplete_(false),
   BOOTSTRAP_TIMEOUT_SECONDS(bootstrapTimeoutSec),
   bootstrapSuccess_(false),
   bootstrapComplete_(false),
   heartbeatIntervalSec_(heartbeatIntervalSec),
   maxMissedHeartbeats_(maxMissedHeartbeats),
   jobExpiryHours_(jobExpiryHours)

{
}

Error Plugin::start()
{
   core::FilePath pluginFile = cluster_->pluginFile();
   if (!pluginFile.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "The specified plugin file does not exist: " + pluginFile.absolutePath(),
                         ERROR_LOCATION);
   }

   // launch the plugin process
   // we bind to static handlers that will check to ensure that the instance
   // is still alive to prevent executing stale (and possibly corrupt) callbacks
   ProcessCallbacks callbacks;
   callbacks.onExit = boost::bind(&Plugin::onExitCallback,
                                  boost::weak_ptr<Plugin>(shared_from_this()),
                                  _1);
   callbacks.onStdout = boost::bind(&Plugin::onStdoutCallback,
                                    boost::weak_ptr<Plugin>(shared_from_this()),
                                    _2);
   callbacks.onStderr = boost::bind(&Plugin::onStderrCallback,
                                    boost::weak_ptr<Plugin>(shared_from_this()),
                                    _2);

   childProcess_ = childProcFactory_(ioService_, pluginFile.absolutePath());
   Error error = childProcess_->run(callbacks);
   if (error)
      return error;

   // negotiate the version.
   error = negotiateVersion();
   if (error)
      return error;

   // perform bootstrapping
   error = bootstrap();
   if (error)
      return error;

   // start heartbeating
   startHeartbeating();

   return Success();
}

void Plugin::startHeartbeating()
{
   heartbeatTimer_.reset(new PluginHeartbeatTimer(ioService_, heartbeatIntervalSec_,
                                                  boost::bind(&Plugin::onSendHeartbeatTimerCallback,
                                                              boost::weak_ptr<Plugin>(shared_from_this())),
                                                  maxMissedHeartbeats_,
                                                  callbacks_.onMissedHeartbeats));
   heartbeatTimer_->start();
}

Error Plugin::stop()
{
   LOCK_MUTEX(mutex_)
   {
      // if we were already stopped, just return success
      if (stopped_) return Success();

      // stop heartbeating
      if (heartbeatTimer_)
         heartbeatTimer_->stop();

      stopped_ = true;

      // kill child process
      if (childProcess_)
      {
         Error error = childProcess_->terminate();
         return error;
      }
   }
   END_LOCK_MUTEX

   // keep compiler happy
   return Success();
}

Error Plugin::negotiateVersion()
{
   LOG_INFO_MESSAGE("Negotiating version with plugin " + cluster_->name());

   boost::unique_lock<boost::mutex> lock(mutex_);

   VersionRequest request;
   sendRequestImpl(request, false);

   // Block until we get a response or timeout.
   bool success = true;
   if (!versionComplete_)
   {
      success = versionSignal_.timed_wait<boost::posix_time::seconds>(
            lock,
            boost::posix_time::seconds(VERSION_TIMEOUT_SECONDS),
            [this]() { return versionComplete_.load(); });
   }

   if (!success)
   {
      return systemError(boost::system::errc::timed_out,
                         "Did not receive VersionResponse from plugin " + cluster_->name() +
                         " within timeout: " + safe_convert::numberToString(VERSION_TIMEOUT_SECONDS) +
                         " seconds",
                         ERROR_LOCATION);
   }
   else if (!versionSuccess_)
   {
      std::string versionStr = std::to_string(version::kPluginApiVersionMajor) +
            "." +
            std::to_string(version::kPluginApiVersionMinor) +
            "." +
            std::to_string(version::kPluginApiVersionHotfix);
      return systemError(boost::system::errc::protocol_error,
                         "Plugin " + cluster_->name() + " does not support this Plugin API version: " + versionStr,
                         ERROR_LOCATION);
   }

   return Success();
}

Error Plugin::bootstrap()
{
   LOG_INFO_MESSAGE("Bootstrapping plugin " + cluster_->name());

   boost::unique_lock<boost::mutex> lock(mutex_);

   // construct a bootstrap request and send it to the plugin
   BootstrapRequest request;
   sendRequestImpl(request, false);

   // block until we get a response or timeout - we do this to
   // ensure that the plugin initializes before we continue execution
   // if the plugin does not respond in a timely fashion, return an error
   bool success = true;
   if (!bootstrapComplete_)
   {
      success = bootstrapSignal_.timed_wait<boost::posix_time::seconds>(
               lock, boost::posix_time::seconds(BOOTSTRAP_TIMEOUT_SECONDS),
               [this](){return bootstrapComplete_.load();});
   }

   if (!success)
   {
      return systemError(boost::system::errc::timed_out,
                         "Did not receive BootstrapResponse from plugin " + cluster_->name() +
                         " within timeout: " + safe_convert::numberToString(BOOTSTRAP_TIMEOUT_SECONDS) +
                         " seconds",
                         ERROR_LOCATION);
   }
   else if (!bootstrapSuccess_)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Failed to properly bootstrap plugin " + cluster_->name(),
                         ERROR_LOCATION);
   }
   else
      return Success();
}

void Plugin::onSendHeartbeatTimerCallback(const boost::weak_ptr<Plugin>& instance)
{
   // check to make sure the instance is still alive
   // if not, we just ignore this callback as it is stale, with no object alive to service it
   if (boost::shared_ptr<Plugin> impl = instance.lock())
   {
      // invoke the actual method on the shared ptr
      impl->onSendHeartbeatTimer();
   }
}

void Plugin::onSendHeartbeatTimer()
{
   // exclusively acquire the mutex for the entire heartbeat operation
   // we do this to ensure that we do not try to heartbeat after we have been freed
   // we do not have to lock in the normal sendRequest flow because we push this responsibility
   // off onto the caller (for more efficiency)
   // this is fairly inexpensive because heartbeating is done infrequently
   LOCK_MUTEX(mutex_)
   {
      if (stopped_)
         return;

      // heartbeat timeout expired - send a new heartbeat
      HeartbeatRequest hb;
      sendHeartbeat(hb);
   }
   END_LOCK_MUTEX
}

std::vector<std::string> Plugin::buildProcessArgs()
{
   job_launcher::Config& config = job_launcher::config();

   std::vector<std::string> args
   {
      kConfigOption kConfigServerUser,
      config.serverUser(),
      kConfigOption kConfigEnableDebugLogging,
      config.enableDebugLogging() ? "1" : "0",
      kConfigOption kConfigScratchPath,
      config.scratchPath().childPath(cluster_->name()).absolutePath(),
      kConfigOption kConfigHeartbeatIntervalSeconds,
      safe_convert::numberToString(heartbeatIntervalSec_),
      kConfigOption kConfigJobExpiryHours,
      safe_convert::numberToString(jobExpiryHours_)
   };

   if (!cluster_->configFile().empty())
   {
      args.push_back(kConfigOption kConfigClusterConfigFile);
      args.push_back(cluster_->configFile());
   }

   return args;
}

boost::shared_ptr<IAsioAsyncChildProcess>
Plugin::createChildProcess(boost::asio::io_service& ioService, const std::string& exePath)
{
   std::vector<std::string> args = buildProcessArgs();

   ProcessOptions options;
   options.threadSafe = true;

   return boost::shared_ptr<IAsioAsyncChildProcess>(new AsioAsyncChildProcess(ioService, exePath, args, options));
}

void Plugin::onExitCallback(const boost::weak_ptr<Plugin>& instance, int exitCode)
{
   // check to make sure the instance is still alive
   // if not, we just ignore this callback as it is stale, with no object alive to service it
   if (boost::shared_ptr<Plugin> impl = instance.lock())
   {
      // invoke the actual method on the shared ptr
      impl->onExit(exitCode);
   }
}

void Plugin::onExit(int exitCode)
{
   LOG_INFO_MESSAGE("Plugin " + cluster_->name() +
                    " exited with code " + safe_convert::numberToString<int>(exitCode));

   // If we are bootstrapping or negotiating version, we do not invoke exit handlers
   // since these calls are synchronous.
   // Instead, notify that bootstrapping failed
   if (!versionComplete_.load())
   {
      LOCK_MUTEX(mutex_)
      {
         versionSuccess_ = false;
         versionComplete_ = true;
         versionSignal_.notify_all();
      }
      END_LOCK_MUTEX
      return;
   }
   else if (!bootstrapComplete_.load())
   {
      LOCK_MUTEX(mutex_)
      {
         bootstrapSuccess_ = false;
         bootstrapComplete_ = true;
         bootstrapSignal_.notify_all();
      }
      END_LOCK_MUTEX
      return;
   }
   if (callbacks_.onExit)
   {
      // notify listener that we have exited
      // we do a function copy here so we do not depend on any member variables
      // as it is possible that while invoking the callback, we are destroyed
      const boost::function<void(int)>& onExit = callbacks_.onExit;
      ioService_.post([onExit, exitCode]{onExit(exitCode);});
   }
}

void Plugin::onStdoutCallback(const boost::weak_ptr<Plugin>& instance, const std::string& output)
{
   // check to make sure the instance is still alive
   // if not, we just ignore this callback as it is stale, with no object alive to service it
   if (boost::shared_ptr<Plugin> impl = instance.lock())
   {
      // invoke the actual method on the shared ptr
      impl->onStdout(output);
   }
}

void Plugin::onStdout(const std::string& output)
{
   std::vector<std::string> messages;
   Error err;

   // we lock here to ensure that whichever thread executes this callback
   // has the latest view of our message handler member
   LOCK_MUTEX(mutex_)
   {
      err = messageHandler_.handleBytes(output.c_str(), output.size(), &messages);

      // reset heartbeat last received time
      // any received data resets this because we don't consider
      // heartbeats necessary unless there has been no activity within the timeout
      if (heartbeatTimer_)
         heartbeatTimer_->receivedHeartbeat();
   }
   END_LOCK_MUTEX

   if (err)
      return handleError(err);

   // post to the io_service to parse messages into response objects and deliver them
   // no ordering of messages is guaranteed as that is not necessary (each message is "stateless")
   // parsing is done on the thread pool because it is an expensive operation
   BOOST_FOREACH(const std::string& message, messages)
   {
      boost::weak_ptr<Plugin> instance(shared_from_this());
      ioService_.post([this, instance, message] {
         parseMessage(instance, message);
      });
   }
}

void Plugin::onStderrCallback(const boost::weak_ptr<Plugin>& instance, const std::string& output)
{
   // check to make sure the instance is still alive
   // if not, we just ignore this callback as it is stale, with no object alive to service it
   if (boost::shared_ptr<Plugin> impl = instance.lock())
   {
      // invoke the actual method on the shared ptr
      impl->onStderr(output);
   }
}

void Plugin::onStderr(const std::string& output)
{
   LOG_INFO_MESSAGE("Received stderr from plugin " + name() + ": " + output);
}

void Plugin::parseMessage(const boost::weak_ptr<Plugin>& instance, const std::string& message)
{
   // check to make sure the instance is still alive
   // if not, we just ignore this callback as it is stale, with no object alive to service it
   if (boost::shared_ptr<Plugin> impl = instance.lock())
   {
      // invoke the actual method on the shared ptr
      impl->parseMessage(message);
   }
}

void Plugin::parseMessage(const std::string& message)
{
   util::debugLog([&] { return "Received message from plugin " + name() + ": " + message; });

   json::Value val;
   if (!json::parse(message, &val) || (val.type() != json::ObjectType))
   {
      Error err = systemError(boost::system::errc::protocol_error,
                              "Received malformed plugin message: " + message,
                              ERROR_LOCATION);

      return handleError(err);
   }

   boost::shared_ptr<PluginResponse> response = PluginResponse::fromJson(val.get_obj());
   if (!response)
   {
      Error err = systemError(boost::system::errc::protocol_error,
                              "Could not deserialize plugin message: " + message,
                              ERROR_LOCATION);

      return handleError(err);
   }

   if (!response->isValid())
   {
      Error err = systemError(boost::system::errc::protocol_error,
                              "Received invalid plugin message: " + message,
                              ERROR_LOCATION);

      return handleError(err);
   }

   // handle message
   if (response->messageType() != ResponseType::Heartbeat)
   {
      if ((response->requestId == 0) && (response->responseId == 0))
      {
         handleVersionResponse(response);
      }
      else if (response->requestId == 1 && response->responseId == 1)
      {
         handleBootstrapResponse(response);
      }
      else if (callbacks_.onResponse)
      {
         // notify listener of the received response object
         callbacks_.onResponse(response);
      }
   }
}

void Plugin::handleError(const Error& error)
{
   BOOST_ASSERT(error);

   // If we are bootstrapping or negotiating version, we do not invoke error handlers
   // since these calls are synchronous.
   // Instead, log the error ourselves and notify that bootstrapping failed
   if (!versionComplete_.load())
   {
      LOG_ERROR(error);
      LOCK_MUTEX(mutex_)
      {
         versionSuccess_ = false;
         versionComplete_ = true;
         versionSignal_.notify_all();
      }
      END_LOCK_MUTEX
      return;
   }
   else if (!bootstrapComplete_.load())
   {
      LOG_ERROR(error);
      LOCK_MUTEX(mutex_)
      {
         bootstrapSuccess_ = false;
         bootstrapComplete_ = true;
         bootstrapSignal_.notify_all();
      }
      END_LOCK_MUTEX
      return;
   }
   else if (callbacks_.onError)
   {
      // post the error to the thread pool
      // this allows the event receiver to clean us up without mangling our members
      // while they are in use
      // we do a function copy here so we do not depend on any member variables
      // as it is possible that while invoking the callback, we are destroyed
      const boost::function<void(const Error&)>& onError = callbacks_.onError;
      ioService_.post([onError, error]{onError(error);});
   }
}

void Plugin::handleBootstrapResponse(const boost::shared_ptr<PluginResponse>& pBootstrap)
{
   // notify that we have completed bootstrapping
   // and cache this response so we can serve it later
   LOCK_MUTEX(mutex_)
   {
      bootstrapSuccess_ = pBootstrap->messageType() == ResponseType::BootstrapResponse;
      bootstrapComplete_ = true;

      // notify bootstrap completion
      bootstrapSignal_.notify_all();
   }
   END_LOCK_MUTEX
}

void Plugin::handleVersionResponse(const boost::shared_ptr<PluginResponse>& pVersionResp)
{
   // Right now we don't look at the version returned in the response, since the plugin will error out if
   // it doesn't support that version, but later on if we decide to keep strict track of the differences
   // between major versions, it's possible the launcher could fall back to an older API version to support
   // an out of date plugin.
   LOCK_MUTEX(mutex_)
   {
      versionSuccess_ = pVersionResp ->messageType() == ResponseType::VersionResponse;
      versionComplete_ = true;

      versionSignal_.notify_all();
   }
   END_LOCK_MUTEX
}

void Plugin::sendHeartbeat(const PluginRequest& request)
{
   // this function assumes we already have exclusive control of the mutex
   sendRequestImpl(request, false);
   if (heartbeatTimer_)
      heartbeatTimer_->sentHeartbeat();
}

void Plugin::sendRequest(const PluginRequest& request)
{
   sendRequestImpl(request);
}

void Plugin::sendRequestImpl(const PluginRequest& request, bool updateHeartbeatTime)
{
   // format request
   std::string message = request.toJson();
   std::string payload = PluginMessageHandler::formatMessage(message);

   util::debugLog([&] { return "Sending message to plugin " + name() + ": " + message; });

   // write the buffer to stdin of the process
   childProcess_->asyncWriteToStdin(payload);

   // check to see if we should update the heartbeat time
   // this is done conditionally since the heartbeating thread needs to lock
   // to prevent crashes on stop, so it already has acquired the mutex
   if (!updateHeartbeatTime)
      return;

   LOCK_MUTEX(mutex_)
   {
      // update last sent heartbeat time
      // every message sent counts as a heartbeat since we only heartbeat
      // when the line has been completely quiet
      if (heartbeatTimer_)
         heartbeatTimer_->sentHeartbeat();
   }
   END_LOCK_MUTEX
}

std::string Plugin::name() const
{
   return cluster_->name();
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

