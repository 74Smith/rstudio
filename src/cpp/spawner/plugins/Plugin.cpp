/*
 * Plugin.cpp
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

#include <boost/asio.hpp>
#include <boost/foreach.hpp>
#include <boost/system/error_code.hpp>
#include <boost/thread.hpp>

#include <core/Error.hpp>
#include <core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/Thread.hpp>

#include <spawner/ConfigConstants.hpp>
#include <spawner/SpawnerConfig.hpp>
#include <spawner/plugins/Plugin.hpp>
#include <spawner/plugins/PluginRequest.hpp>
#include <spawner/Util.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

namespace {

std::vector<std::string> buildProcessArgs()
{
   spawner::Config& config = spawner::config();

   std::vector<std::string> args
   {
      kConfigOption kConfigServerUser,
      config.serverUser(),
      kConfigOption kConfigEnableDebugLogging,
      config.enableDebugLogging() ? "1" : "0",
      kConfigOption kConfigScratchPath,
      config.scratchPath().absolutePath()
   };

   return args;
}

} // anonymous namespace

using namespace rstudio::core;
using namespace rstudio::core::system;

Plugin::Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
               const PluginCallbacks& callbacks) :
   Plugin(ioService, cluster, callbacks, boost::bind(&Plugin::createChildProcess, this, _1, _2),
          DEFAULT_BOOTSTRAP_TIMEOUT_SECONDS, DEFAULT_HEARTBEAT_INTERVAL_SECONDS,
          DEFAULT_MAX_MISSED_HEARTBEATS)

{
}

Plugin::Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
               const PluginCallbacks& callbacks, ChildProcFactory factory, int bootstrapTimeoutSec,
               int heartbeatIntervalSec, int maxMissedHeartbeats) :
   ioService_(ioService), cluster_(cluster), callbacks_(callbacks), stopped_(false),
   childProcFactory_(factory),
   BOOTSTRAP_TIMEOUT_SECONDS(bootstrapTimeoutSec),
   bootstrapSuccess_(false),
   bootstrapComplete_(false),
   HEARTBEAT_INTERVAL_SECONDS(heartbeatIntervalSec),
   MAX_MISSED_HEARTBEATS(maxMissedHeartbeats),
   missedHeartbeats_(0),
   lastSentHeartbeatTime_(boost::posix_time::second_clock::universal_time()),
   lastReceivedHeartbeatTime_(boost::posix_time::second_clock::universal_time())
{
}

Error Plugin::start()
{
   // ensure plugin exists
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

   childProcess_ = childProcFactory_(ioService_, pluginFile.absolutePath());
   Error error = childProcess_->run(callbacks);
   if (error)
      return error;

   // perform bootstrapping
   error = bootstrap();
   if (error)
      return error;

   startHeartbeating();

   return Success();
}

Error Plugin::stop()
{
   LOCK_MUTEX(mutex_)
   {
      // if we were already stopped, just return success
      if (stopped_) return Success();

      // stop heartbeating
      if (heartbeatTimer_)
         heartbeatTimer_->cancel();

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

Error Plugin::bootstrap()
{
   LOG_INFO_MESSAGE("Bootstrapping plugin " + cluster_->name());

   boost::unique_lock<boost::mutex> lock(mutex_);

   // construct a cluster info request and send it to the plugin
   ClusterInfoRequest request;
   sendRequestImpl(request, false);

   // block until we get a response or timeout - we do this to
   // ensure that the plugin initializes before we continue execution
   // if the plugin does not respond in a timely fashion, return an error
   bool success = true;
   if (!bootstrapComplete_)
   {
      success = bootstrapSignal_.timed_wait<boost::posix_time::seconds>(
               lock, boost::posix_time::seconds(BOOTSTRAP_TIMEOUT_SECONDS));
   }

   if (!success)
   {
      return systemError(boost::system::errc::timed_out,
                         "Did not receive ClusterInfoResponse from plugin " + cluster_->name() +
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

void Plugin::startHeartbeating()
{
   // continuously send heartbeats on a timer
   heartbeatTimer_.reset(
            new boost::asio::deadline_timer(ioService_,
                                            boost::posix_time::seconds(HEARTBEAT_INTERVAL_SECONDS)));

   heartbeatTimer_->async_wait(boost::bind(&Plugin::onHeartbeatTimer,
                                           shared_from_this(),
                                           boost::asio::placeholders::error));
}

void Plugin::onHeartbeatTimer(const boost::system::error_code& ec)
{
   using namespace boost::posix_time;

   if (ec == boost::asio::error::operation_aborted)
      return;

   ptime now = second_clock::universal_time();
   bool missedHeartbeats = false;

   // exclusively acquire the mutex for the entire heartbeat operation
   // we do this to ensure that we do not try to heartbeat after we have been freed
   // we do not have to lock in the normal sendRequest flow because we push this responsibility
   // off onto the caller (for more efficiency)
   // this is fairly inexpensive because heartbeating is done infrequently
   LOCK_MUTEX(mutex_)
   {
      if (stopped_) return;

      // check the last heartbeat time and if our child has missed any heartbeats
      ptime lastHeartbeatTime;
      lastHeartbeatTime = lastSentHeartbeatTime_;
      if (now - lastReceivedHeartbeatTime_ > seconds(HEARTBEAT_INTERVAL_SECONDS))
      {
         missedHeartbeats_ += 1;
         if (missedHeartbeats_ == MAX_MISSED_HEARTBEATS)
            missedHeartbeats = true;
      }

      if (missedHeartbeats)
      {
         if (callbacks_.onMissedHeartbeats)
         {
            // notify listener that we have missed heartbeats
            // we do a function copy here so we do not depend on any member variables
            // as it is possible that while invoking the callback, we are destroyed
            const boost::function<void(void)>& onMissedHeartbeats = callbacks_.onMissedHeartbeats;
            ioService_.post([onMissedHeartbeats]{onMissedHeartbeats();});
         }
      }

      int nextHeartbeatSec = (seconds(HEARTBEAT_INTERVAL_SECONDS) - (now - lastHeartbeatTime)).total_seconds();
      if (nextHeartbeatSec <= 0)
      {
         // heartbeat timeout expired - send a new heartbeat
         HeartbeatRequest hb;
         sendHeartbeat(hb);
         nextHeartbeatSec = HEARTBEAT_INTERVAL_SECONDS;
      }

      // continuously send heartbeats on a timer by calling this method
      heartbeatTimer_.reset(new boost::asio::deadline_timer(ioService_,
                                                            boost::posix_time::seconds(nextHeartbeatSec)));
      heartbeatTimer_->async_wait(boost::bind(&Plugin::onHeartbeatTimer, this,
                                              boost::asio::placeholders::error));
   }
   END_LOCK_MUTEX
}

boost::shared_ptr<IAsioAsyncChildProcess>
Plugin::createChildProcess(boost::asio::io_service& ioService, const std::string& exePath)
{
   std::vector<std::string> args = buildProcessArgs();
   ProcessOptions options;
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

   // if we are bootstrapping, we do not invoke exit handlers
   // since the bootstrap call is synchronous
   // instead, notify that bootstrapping failed
   if (!bootstrapComplete_.load())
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
      lastReceivedHeartbeatTime_ = boost::posix_time::second_clock::universal_time();
      missedHeartbeats_ = 0;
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
   if (response->messageType() == ResponseType::ClusterInfoResponse)
      handleClusterInfo(response);
   else if (response->messageType() != ResponseType::Heartbeat &&
            callbacks_.onResponse)
   {
      // notify listener of the received response object
      callbacks_.onResponse(response);
   }
}

void Plugin::handleError(const Error& error)
{
   BOOST_ASSERT(error);

   // if we are bootstrapping, we do not invoke error handlers
   // since the bootstrap call is synchronous
   // instead, log the error ourselves and notify that bootstrapping failed
   if (!bootstrapComplete_.load())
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

void Plugin::handleClusterInfo(const boost::shared_ptr<PluginResponse>& pInfo)
{
   // notify that we have completed bootstrapping
   // and cache this response so we can serve it later
   LOCK_MUTEX(mutex_)
   {
      bootstrapSuccess_ = true;
      bootstrapComplete_ = true;
      clusterInfo_ = boost::static_pointer_cast<ClusterInfoResponse>(pInfo);
      bootstrapSignal_.notify_all();
   }
   END_LOCK_MUTEX
}

boost::shared_ptr<ClusterInfoResponse> Plugin::getClusterInfo() const
{
   return clusterInfo_;
}

void Plugin::sendHeartbeat(const PluginRequest& request)
{
   // this function assumes we already have exclusive control of the mutex
   sendRequestImpl(request, false);
   lastSentHeartbeatTime_ = boost::posix_time::second_clock::universal_time();
}

void Plugin::sendRequest(const PluginRequest& request)
{
   sendRequestImpl(request);
}

void Plugin::sendRequestImpl(const PluginRequest& request, bool updateHeartbeatTime)
{
   // serialize request to json
   std::string message = request.toJson();
   size_t size = boost::asio::detail::socket_ops::host_to_network_long(message.size());

   // write header and message to one buffer
   std::string payload;
   payload.append(reinterpret_cast<char*>(&size), PluginMessageHandler::MESSAGE_HEADER_SIZE);
   payload += message;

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
      lastSentHeartbeatTime_ = boost::posix_time::second_clock::universal_time();
   }
   END_LOCK_MUTEX
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio

