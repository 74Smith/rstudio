/*
 * PluginManager.cpp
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

#include <boost/bind.hpp>
#include <boost/foreach.hpp>
#include <boost/thread.hpp>

#include <core/http/Response.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/Crypto.hpp>

#include <spawner/plugins/PluginManager.hpp>
#include <spawner/Util.hpp>

using namespace rstudio::core;
using namespace rstudio::core::http;

namespace rstudio {
namespace spawner {
namespace plugins {

PluginManager::PluginManager(boost::asio::io_service& ioService,
                             const std::vector<boost::shared_ptr<Cluster> >& clusters,
                             boost::function<void(void)> onTotalFailure) :
   PluginManager(ioService, clusters, onTotalFailure, PluginFactory())
{
}

PluginManager::PluginManager(boost::asio::io_service& ioService,
                             const std::vector<boost::shared_ptr<Cluster> >& clusters,
                             boost::function<void(void)> onTotalFailure,
                             PluginFactory factory) :
   ioService_(ioService), stopping_(false), onTotalFailure_(onTotalFailure), pluginFactory_(factory)
{
   // construct a new plugin for each cluster and store in the plugins map
   BOOST_FOREACH(const boost::shared_ptr<Cluster>& cluster, clusters)
   {
      boost::shared_ptr<Plugin> plugin = createPlugin(cluster);
      std::pair<std::string, boost::shared_ptr<Plugin> > pair(cluster->name(), plugin);
      plugins_.insert(pair);
   }
}

boost::shared_ptr<Plugin> PluginManager::createPlugin(const boost::shared_ptr<Cluster>& cluster)
{
   // create and store plugin state to track ancillary information about the plugin
   PluginState& state = pluginState_[cluster->name()];

   // construct callbacks
   PluginCallbacks callbacks;
   callbacks.onResponse = boost::bind(&PluginManager::onResponse, this, cluster, _1);
   callbacks.onMissedHeartbeats = boost::bind(&PluginManager::onHeartbeatFailure, this, cluster);
   callbacks.onError = boost::bind(&PluginManager::onError, this, cluster, _1);

   // for the exit callback, we supply the instance id of the plugin
   // we do this to ensure that we only care about the exit of the currently running plugin
   // this is necessary because we can voluntarily restart the plugin and no longer care about its exit
   // without a check on the instance id, we'd be concerned about exits of old plugin processes that
   // no longer matter
   callbacks.onExit = boost::bind(&PluginManager::onExit, this,
                                  state.instanceCounter.fetch_add(1) + 1, cluster, _1);

   if (pluginFactory_)
      return pluginFactory_(ioService_, cluster, callbacks);
   else
      return boost::shared_ptr<Plugin>(new Plugin(ioService_, cluster, callbacks));
}

Error PluginManager::start()
{
   boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);

   // start each of the plugins
   // we fail out immediately if one of them cannot be started
   BOOST_FOREACH(const PluginMap::value_type& value, plugins_)
   {
      Error error = value.second->start();
      if (error)
      {
         sharedLock.unlock();

         LOG_ERROR_MESSAGE("Could not start plugin " + value.first);

         // remove the invalid plugin from the map
         removePlugin(value.first);

         return error;
      }
   }

   return Success();
}

bool PluginManager::stop()
{
   stopping_ = true;

   boost::unique_lock<boost::shared_mutex> lock(mutex_);

   // stop each of the plugins
   // this is a best-effort method so we do not propagate errors
   BOOST_FOREACH(const PluginMap::value_type& value, plugins_)
   {
      Error error = value.second->stop();
      if (error)
         LOG_ERROR(error);
   }

   // wait until all of our child processes have exited
   bool timedOut =
         !stopCondition_.timed_wait<boost::unique_lock<boost::shared_mutex>, boost::posix_time::seconds>
            (lock, boost::posix_time::seconds(30));

   if (timedOut)
      LOG_ERROR_MESSAGE("Timed out waiting for all plugins to exit gracefully");

   return !timedOut;
}

Error PluginManager::sendRequest(const SubmitJobRequest& request,
                                 JobStateResponseHandler onResponse, ErrorResponseHandler onError)
{
   return sendRequestImpl(request.cluster, request, onResponse, onError);
}

Error PluginManager::sendRequest(const JobStateRequest& request,
                                 JobStateResponseHandler onResponse,
                                 ErrorResponseHandler onError)
{
   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse, onError);
}

Error PluginManager::sendRequest(const JobStatusRequest& request,
                                 JobStatusResponseHandler onResponse, ErrorResponseHandler onError)
{
   const std::string& jobId = request.jobId;

   if (jobId == "*")
   {
      // send this request to all plugins
      // copy the map - this is fairly cheap and allows us to safely
      // capture the state of the plugins and then release the lock
      // before attempting to send the request which again acquires the lock
      // (we cannot recursively acquire the lock or deadlock will occur)
      boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);
      PluginMap mapCopy = plugins_;
      sharedLock.unlock();

      BOOST_FOREACH(const PluginMap::value_type& value, mapCopy)
      {
         Error error = sendRequestImpl(value.first, request, onResponse, onError);
         if (error)
            return error;
      }

      return Success();
   }

   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse, onError);
}

Error PluginManager::sendRequest(const JobControlRequest& request,
                                 JobControlResponseHandler onResponse, ErrorResponseHandler onError)
{
   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse, onError);
}

Error PluginManager::sendRequest(const JobOutputRequest& request,
                                 JobOutputResponseHandler onResponse, ErrorResponseHandler onError)
{
   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse, onError);
}

Error PluginManager::sendRequest(const JobResourceUtilizationRequest& request,
                                 JobResourceUtilizationResponseHandler onResponse,
                                 ErrorResponseHandler onError)
{
   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse, onError);
}

Error PluginManager::sendRequestImpl(const std::string& cluster, const PluginRequest& request,
                                     ResponseCallback callback, ErrorResponseHandler onError)
{
   // check to see if we have a plugin for this particular job's cluster
   boost::shared_ptr<Plugin> plugin = getPlugin(cluster);
   if (!plugin)
   {
      // no cluster found for the job - return not found
      return systemError(status::NotFound, "Unknown Job ID", ERROR_LOCATION);
   }

   // insert the specified callback and error handler into the callbacks map
   insertCallback(request.requestId, callback, onError, cluster);
   plugin->sendRequest(request);

   return Success();
}

// visitor used to properly invoke the desired resonse callback
// with the correct pointer types
struct CallbackVisitor : public boost::static_visitor<>
{
   CallbackVisitor(uint64_t requestId, boost::shared_ptr<PluginResponse> response,
                   ErrorResponseHandler onError) :
      requestId(requestId), response(response), onError(onError) {}

   uint64_t requestId;
   boost::shared_ptr<PluginResponse> response;
   ErrorResponseHandler onError;

   void operator()(JobStateResponseHandler handler) const
   {
      if(response->responseType() != ResponseType::JobStateResponse)
      {
         handleInvalidResponseError(ResponseType::JobStateResponse);
         return;
      }

      handler(boost::static_pointer_cast<JobStateResponse>(response));
   }

   void operator()(JobStatusResponseHandler handler) const
   {
      if(response->responseType() != ResponseType::JobStatusResponse)
      {
         handleInvalidResponseError(ResponseType::JobStatusResponse);
         return;
      }

      handler(boost::static_pointer_cast<JobStatusResponse>(response));
   }

   void operator()(JobControlResponseHandler handler) const
   {
      if(response->responseType() != ResponseType::JobControlResponse)
      {
         handleInvalidResponseError(ResponseType::JobControlResponse);
         return;
      }

      handler(boost::static_pointer_cast<JobControlResponse>(response));
   }

   void operator()(JobOutputResponseHandler handler) const
   {
      if(response->responseType() != ResponseType::JobOutputResponse)
      {
         handleInvalidResponseError(ResponseType::JobOutputResponse);
         return;
      }

      handler(boost::static_pointer_cast<JobOutputResponse>(response));
   }

   void operator()(JobResourceUtilizationResponseHandler handler) const
   {
      if(response->responseType() != ResponseType::JobResourceUtilizationResponse)
      {
         handleInvalidResponseError(ResponseType::JobResourceUtilizationResponse);
         return;
      }

      handler(boost::static_pointer_cast<JobResourceUtilizationResponse>(response));
   }

   void handleInvalidResponseError(ResponseType expectedResponseType) const
   {
      int messageType = static_cast<int>(response->responseType());
      Error err = systemError(boost::system::errc::protocol_error,
                              "Invalid message type " +
                              safe_convert::numberToString(messageType) +
                              " received for request " +
                              safe_convert::numberToString(requestId) +
                              " but expected message type " +
                              safe_convert::numberToString(static_cast<int>(expectedResponseType)),
                              ERROR_LOCATION);
      LOG_ERROR(err);

      boost::shared_ptr<ErrorResponse> er(
               new ErrorResponse(ResponseError::InvalidResponse, err.getProperty("description")));
      er->requestId = requestId;
      er->responseId = response->responseId;
      onError(er);
   }
};

void PluginManager::onResponse(const boost::shared_ptr<Cluster>& cluster,
                               boost::shared_ptr<PluginResponse> response)
{
   std::vector<uint64_t> requestIds;

   // determine which request callbacks correspond to this response
   switch(response->responseType())
   {
      case ResponseType::JobStateResponse:
      case ResponseType::JobOutputResponse:
      case ResponseType::JobControlResponse:
      case ResponseType::JobResourceUtilizationResponse:
      {
         requestIds.push_back(response->requestId);
         break;
      }
      case ResponseType::JobStatusResponse:
      {
         boost::shared_ptr<JobStatusResponse> jobStatus =
               boost::static_pointer_cast<JobStatusResponse>(response);
         requestIds = jobStatus->requestIds;
         break;
      }
      case ResponseType::ErrorResponse:
      {
         // no need to visit - directly call the error handler
         boost::shared_ptr<ErrorResponse> error = boost::static_pointer_cast<ErrorResponse>(response);
         uint64_t requestId = error->requestId;
         boost::optional<CallbackInfo> callbacks = consumeCallbacks(requestId, cluster->name());
         if (!callbacks)
         {
            util::debugLog([requestId]{return "Received error response for unregistered callback with id " +
                                               safe_convert::numberToString(requestId);});
            return;
         }
         else
         {
            if (callbacks->onError)
               callbacks->onError(error);
            return;
         }
         break;
      }
      default:
         int messageType = static_cast<int>(response->responseType());
         LOG_ERROR_MESSAGE("Invalid message type received: " +
                           safe_convert::numberToString(messageType));
         return;
   }

   BOOST_FOREACH(const uint64_t& requestId, requestIds)
   {
      boost::optional<CallbackInfo> callbacks = consumeCallbacks(requestId, cluster->name());
      if (!callbacks)
      {
         util::debugLog([requestId]{return "Received response for unregistered callback with id " +
                                            safe_convert::numberToString(requestId);});
         continue;
      }

      // create and call a visitor which will handle invoking
      // the callback with the correct message pointer type
      CallbackVisitor visitor(requestId, response, callbacks->onError);
      boost::apply_visitor(visitor, callbacks->onResponse);
   }
}

bool PluginManager::encodeJobId(const std::string& cluster, const std::string& jobId, std::string* pEncoded)
{
   // construct the combined job-id string
   std::string id = cluster + ":" + jobId;

   // base-64 encode the id
   std::vector<unsigned char> data;
   std::copy(id.begin(), id.end(), std::back_inserter(data));

   Error error = core::system::crypto::base64Encode(data, pEncoded);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return true;
}

bool PluginManager::decodeJobId(const std::string& jobId, std::string* pCluster, std::string* pRealId)
{
   // base-64 decode the job ID
   std::vector<unsigned char> decoded;
   Error error = core::system::crypto::base64Decode(jobId, &decoded);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // construct a string representation of the decoded data
   std::string decodedJobId(decoded.begin(), decoded.end());

   // parse the decoded job ID into its parts
   size_t loc = decodedJobId.find(':');
   if (loc == std::string::npos)
   {
      LOG_ERROR_MESSAGE("Decoded Job ID is invalid: " + decodedJobId);
      return false;
   }

   *pCluster = decodedJobId.substr(0, loc);
   *pRealId = decodedJobId.substr(loc);
   return true;
}

void PluginManager::onHeartbeatFailure(const boost::shared_ptr<Cluster>& cluster)
{
   const std::string& pluginName = cluster->name();
   LOG_ERROR_MESSAGE("Plugin " + pluginName + " failed to heartbeat. Attempting to restart...");

   if (!restartPlugin(cluster) && plugins_.empty() && onTotalFailure_)
   {
      // all of our plugins have failed. signal total failure
      ioService_.post([this]{onTotalFailure_();});
   }
}

void PluginManager::onError(const boost::shared_ptr<Cluster>& cluster, const core::Error& error)
{
   const std::string& pluginName = cluster->name();

   LOG_ERROR(error);
   LOG_ERROR_MESSAGE("Plugin " + pluginName + " received an error. Attempting to restart...");

   if (!restartPlugin(cluster) && plugins_.empty() && onTotalFailure_)
   {
      // all of our plugins have failed. signal total failure
      ioService_.post([this]{onTotalFailure_();});
   }
}

void PluginManager::onExit(int instanceCounter, const boost::shared_ptr<Cluster>& cluster, int exitCode)
{
   const std::string& pluginName = cluster->name();

   // retrieve the plugin object that this exit event was fired for
   boost::shared_ptr<Plugin> plugin = getPlugin(pluginName);
   if (!plugin)
   {
      util::debugLog([pluginName]{return "Received exit event for unavailable plugin: " + pluginName;});
      return;
   }

   // check to see if we are in the process of stopping
   bool stopping = stopping_.load();
   if (stopping)
   {
      // we are stopping - we do not care that this plugin has exited as it was likely on purpose
      // simply remove it from the map
      removePlugin(pluginName);

      // if there are no more plugins in the map, signal that we are finished stopping
      boost::upgrade_lock<boost::shared_mutex> upgradeLock(mutex_);
      bool empty = plugins_.empty();
      if (empty)
      {
         boost::upgrade_to_unique_lock<boost::shared_mutex> uniqueLock(upgradeLock);
         stopCondition_.notify_all();
      }
   }
   else
   {
      // check to see if we are in the process of restarting this plugin
      // if so, we don't need to do anything
      // note we do not need to lock for plugin state map as it is NEVER written to after construction
      PluginState& state = pluginState_[pluginName];
      if (!state.isRestarting.load())
         return;

      // check to make sure that this exit belongs to the current plugin instance
      // if not, just ignore it as it is stale information
      if (state.instanceCounter.load() != instanceCounter)
         return;

      // this is a legitimate premature exit, so restart the plugin
      LOG_ERROR_MESSAGE("Plugin " + pluginName + " exited with code " +
                        safe_convert::numberToString(exitCode) + " prematurely. Attemping to restart...");

      if (!restartPlugin(cluster) && plugins_.empty() && onTotalFailure_)
      {
         // all of our plugins have failed. signal total failure
         ioService_.post([this]{onTotalFailure_();});
      }
   }
}

bool PluginManager::restartPlugin(const boost::shared_ptr<Cluster>& cluster)
{
   const std::string& pluginName = cluster->name();

   // retrieve the plugin object that we need to stop
   boost::shared_ptr<Plugin> plugin = getPlugin(pluginName);
   if (!plugin)
   {
      LOG_ERROR_MESSAGE("Could not restart unknown plugin: " + pluginName);
      return false;
   }

   // remove the plugin from the map so it cannot be used in its invalid state
   boost::unique_lock<boost::shared_mutex> lock(mutex_);
   plugins_.erase(pluginName);
   lock.unlock();

   // mark that this plugin is being restarted
   PluginState& state = pluginState_[pluginName];
   state.isRestarting.store(true);

   // create a new plugin object
   // this also increments the new instance ID so the subsequent call to stop
   // ensures that we ignore the exit callback invoked by the child process
   boost::shared_ptr<Plugin> newPlugin = createPlugin(cluster);

   // stop the plugin
   Error error = plugin->stop();
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not stop plugin during restart: " + pluginName);
      LOG_ERROR(error);
   }

   // cancel all outstanding requests for this plugin
   // this is done to ensure the caller does not wait for a response that will never come
   cancelAllOutstandingRequests(pluginName);

   // start the new plugin
   error = newPlugin->start();
   state.isRestarting.store(false);
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not restart plugin: " + pluginName +
                        " Plugin will no longer be available.");
      LOG_ERROR(error);

      return false;
   }

   // insert the new plugin into the map
   insertPlugin(pluginName, newPlugin);

   LOG_INFO_MESSAGE("Successfully restarted plugin " + pluginName);
   return true;
}

boost::shared_ptr<Plugin> PluginManager::getPlugin(const std::string& name)
{
   boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);
   PluginMap::iterator iter = plugins_.find(name);
   sharedLock.unlock();

   if (iter == plugins_.end())
      return boost::shared_ptr<Plugin>();
   else
      return iter->second;
}

void PluginManager::insertPlugin(const std::string& name, const boost::shared_ptr<Plugin>& plugin)
{
   std::pair<std::string, boost::shared_ptr<Plugin> > pair(name, plugin);

   // acquire write access to modify the map
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);
   plugins_.insert(pair);
}

void PluginManager::removePlugin(const std::string& name)
{
   // acquire write access to modify the map
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);
   plugins_.erase(name);
}

void PluginManager::insertCallback(uint64_t requestId, ResponseCallback callback,
                                   ErrorResponseHandler onError, const std::string& cluster)
{
   CallbackInfo callbackInfo(callback, onError, cluster);
   std::pair<uint64_t, CallbackInfo> pair(requestId, callbackInfo);

   // acquire write access to modify the map/set
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);
   callbacks_.insert(pair);

   PluginState& state = pluginState_[cluster];
   state.outstandingRequests.insert(requestId);
}

boost::optional<PluginManager::CallbackInfo> PluginManager::consumeCallbacks(uint64_t requestId,
                                                                             const std::string& clusterName)
{
   // acquire write access to modify the map/set
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);

   CallbackMap::iterator iter = callbacks_.find(requestId);
   if (iter == callbacks_.end())
      return boost::none;

   boost::optional<CallbackInfo> info = iter->second;
   callbacks_.erase(iter);

   PluginState& state = pluginState_[clusterName];
   state.outstandingRequests.erase(requestId);

   return info;
}

void PluginManager::cancelAllOutstandingRequests(const std::string& pluginName)
{
   std::set<uint64_t> requests;
   boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);
   PluginState& state = pluginState_[pluginName];
   requests = state.outstandingRequests;
   sharedLock.unlock();

   BOOST_FOREACH(const uint64_t& requestId, requests)
   {
      // invoke the error callback for each request
      boost::optional<CallbackInfo> callbacks = consumeCallbacks(requestId, pluginName);
      if (!callbacks)
      {
         util::debugLog([pluginName, requestId]{return "While canceling plugin requests for plugin " +
                                                pluginName + ", no request found for id: " +
                                                safe_convert::numberToString(requestId);});
         continue;
      }

      if (!callbacks->onError)
         continue;

      ErrorResponseHandler handler = callbacks->onError;
      boost::shared_ptr<ErrorResponse> er(
               new ErrorResponse(ResponseError::PluginRestarted, "The plugin is being restarted"));
      ioService_.post([er, handler]{handler(er);});
   }
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
