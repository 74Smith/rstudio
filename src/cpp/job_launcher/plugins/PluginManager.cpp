/*
 * PluginManager.cpp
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

#include <launcher/plugins/PluginManager.hpp>

#include <boost/asio.hpp>
#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/http/Response.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/Thread.hpp>

#include <launcher/Util.hpp>

using namespace rstudio::core;
using namespace rstudio::core::http;

namespace rstudio {
namespace job_launcher {
namespace plugins {

PluginManager::PluginManager(unsigned int numThreads,
                             const std::vector<boost::shared_ptr<Cluster> >& clusters,
                             unsigned int requestTimeoutSeconds,
                             unsigned int bootstrapTimeoutSeconds,
                             unsigned int heartbeatIntervalSeconds,
                             unsigned int jobExpiryHours,
                             uint32_t maxMessageSize,
                             boost::function<void(void)> onTotalFailure) :
   PluginManager(numThreads, clusters, requestTimeoutSeconds, bootstrapTimeoutSeconds,
                 heartbeatIntervalSeconds, jobExpiryHours, maxMessageSize, onTotalFailure,
                 PluginFactory())
{
}

PluginManager::PluginManager(unsigned int numThreads,
                             const std::vector<boost::shared_ptr<Cluster> >& clusters,
                             unsigned int requestTimeoutSeconds,
                             boost::function<void(void)> onTotalFailure,
                             PluginFactory factory) :
   PluginManager(numThreads, clusters, requestTimeoutSeconds, 0, 0, DEFAULT_JOB_EXPIRY_HOURS, 0, onTotalFailure, factory)
{
}

PluginManager::PluginManager(unsigned int numThreads,
                             const std::vector<boost::shared_ptr<Cluster> >& clusters,
                             unsigned int requestTimeoutSeconds,
                             unsigned int bootstrapTimeoutSeconds,
                             unsigned int heartbeatIntervalSeconds,
                             unsigned int jobExpiryHours,
                             uint32_t maxMessageSize,
                             boost::function<void(void)> onTotalFailure,
                             PluginFactory factory) :
   numThreads_(numThreads), clusters_(clusters), REQUEST_TIMEOUT_SECONDS(requestTimeoutSeconds),
   bootstrapTimeoutSeconds_(bootstrapTimeoutSeconds), heartbeatIntervalSeconds_(heartbeatIntervalSeconds),
   jobExpiryHours_(jobExpiryHours), maxMessageSize_(maxMessageSize), stopping_(false),
   onTotalFailure_(onTotalFailure), pluginFactory_(factory)
{
   // store allowed groups for each cluster in a map for easy lookup
   // this will be used to authorize incoming requests
   BOOST_FOREACH(const boost::shared_ptr<Cluster>& cluster, clusters_)
   {
      clusterGroups_[cluster->name()] = cluster->allowedGroups();
   }
}

boost::shared_ptr<Plugin> PluginManager::createPlugin(const boost::shared_ptr<Cluster>& cluster)
{
   // if it doesn't altready exist, create and store plugin state
   // to track ancillary information about the plugin
   boost::shared_ptr<PluginState>& state = pluginState_[cluster->name()];
   if (!state)
      state.reset(new PluginState());

   // for callbacks, we supply the instance id of the plugin
   // we do this to ensure that we only care about events from the currently running plugin
   // this is necessary because we can voluntarily restart the plugin and no longer care about its callbacks
   // without a check on the instance id, we'd be concerned about callbacks of old plugin processes that
   // no longer matter
   int instanceCounter = state->instanceCounter.fetch_add(1) + 1;

   // construct callbacks
   // we use shared_from_this() as our instance to ensure that all callbacks have a chance to run to completion
   // before the plugin manager is destructed
   PluginCallbacks callbacks;
   callbacks.onResponse = boost::bind(&PluginManager::onResponse, shared_from_this(),
                                      instanceCounter, cluster, _1);
   callbacks.onMissedHeartbeats = boost::bind(&PluginManager::onHeartbeatFailure, shared_from_this(),
                                              instanceCounter, cluster);
   callbacks.onError = boost::bind(&PluginManager::onError, shared_from_this(), instanceCounter,
                                   cluster, _1);
   callbacks.onExit = boost::bind(&PluginManager::onExit, shared_from_this(),
                                  instanceCounter, cluster, _1);

   if (pluginFactory_)
      return pluginFactory_(ioService_, cluster, callbacks);
   else
      return boost::shared_ptr<Plugin>(
               new Plugin(ioService_, cluster, callbacks, bootstrapTimeoutSeconds_,
                          heartbeatIntervalSeconds_, jobExpiryHours_, maxMessageSize_));
}

Error PluginManager::start()
{
   boost::unique_lock<boost::shared_mutex> lock(mutex_);

   // start threads to handle processing of ioservice work items
   for (int i = 0; i < numThreads_; ++i)
   {
      // run the thread
      boost::shared_ptr<boost::thread> pThread(new boost::thread(&PluginManager::runServiceThread,
                                               shared_from_this()));

      // add to list of threads
      threads_.push_back(pThread);
   }

   // construct a new plugin for each cluster and store in the plugins map
   BOOST_FOREACH(const boost::shared_ptr<Cluster>& cluster, clusters_)
   {
      boost::shared_ptr<Plugin> plugin = createPlugin(cluster);
      std::pair<std::string, boost::shared_ptr<Plugin> > pair(cluster->name(), plugin);
      plugins_.insert(pair);
   }

   // start each of the plugins
   // we fail out immediately if one of them cannot be started
   BOOST_FOREACH(const PluginMap::value_type& value, plugins_)
   {
      Error error = value.second->start();
      if (error)
      {
         LOG_ERROR_MESSAGE("Could not start plugin " + value.first);

         // remove the invalid plugin from the map
         plugins_.erase(value.first);

         return error;
      }
   }

   return Success();
}

void PluginManager::runServiceThread()
{
   // create a work item to ensure that we do not exit when we run out
   // of callbacks to run - we want to keep running until explicitly stopped
   boost::asio::io_service::work work(ioService_);

   ioService_.run();
}

void PluginManager::stop()
{
   LOG_INFO_MESSAGE("Stopping PluginManager");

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
   if (!plugins_.empty())
   {
      bool timedOut =
         !stopCondition_.timed_wait<boost::unique_lock<boost::shared_mutex>, boost::posix_time::seconds>
            (lock, boost::posix_time::seconds(30),
             [this](){return plugins_.empty();});

      if (timedOut)
         LOG_ERROR_MESSAGE("Timed out waiting for all plugins to exit gracefully");
   }

   // clear the plugins, allowing us to properly free any that did not exit
   plugins_.clear();

   lock.unlock();

   // stop our io_service
   ioService_.stop();

   // wait for all of our threads to exit
   BOOST_FOREACH(const boost::shared_ptr<boost::thread>& thread, threads_)
   {
      thread->join();
   }
}

Status PluginManager::getCurrentStatus()
{
   boost::unique_lock<boost::shared_mutex> lock(mutex_);
   Status status = status_;
   lock.unlock();

   util::debugLog([&]{return "Retrieved current status: " + status.toString();});
   return status;
}

Error PluginManager::sendRequest(const std::string& cluster, const SubmitJobRequest& request,
                                 JobStateResponseHandler onResponse, ErrorResponseHandler onError,
                                 OnCompleteHandler onComplete)
{
   return sendRequestImpl(cluster, request, onResponse, onError, onComplete, true);
}

Error PluginManager::sendRequest(const std::string& cluster,
                                 const JobStateRequest& request,
                                 JobStateResponseHandler onResponse,
                                 ErrorResponseHandler onError,
                                 OnCompleteHandler onComplete)
{
   return sendRequestImpl(cluster, request, onResponse, onError, onComplete, true);
}

Error PluginManager::sendRequest(const std::string& cluster, const JobStatusRequest& request,
                                 StreamCancellationHandle* pCancelHandle,
                                 JobStatusResponseHandler onResponse, ErrorResponseHandler onError,
                                 OnCompleteHandler onComplete)
{
   JobStatusRequest cancelRequest(request.requestId,
                                  request.requestUsername,
                                  request.username,
                                  request.encodedJobId,
                                  request.jobId,
                                  true);

   pCancelHandle->reset(new StreamHandle(boost::bind(&PluginManager::sendCancelRequest,
                                                     shared_from_this(), cluster, cancelRequest)));

   return sendRequestImpl(cluster, request, onResponse, onError, onComplete, false);
}

Error PluginManager::sendRequest(const std::string& cluster, const JobControlRequest& request,
                                 JobControlResponseHandler onResponse, ErrorResponseHandler onError,
                                 OnCompleteHandler onComplete)
{
   return sendRequestImpl(cluster, request, onResponse, onError, onComplete, true);
}

Error PluginManager::sendRequest(const std::string& cluster, const JobOutputRequest& request,
                                 StreamCancellationHandle* pCancelHandle,
                                 JobOutputResponseHandler onResponse, ErrorResponseHandler onError,
                                 OnCompleteHandler onComplete)
{
   JobOutputRequest cancelRequest(request.requestId,
                                  request.requestUsername,
                                  request.username,
                                  request.encodedJobId,
                                  request.jobId,
                                  true);

   pCancelHandle->reset(new StreamHandle(boost::bind(&PluginManager::sendCancelRequest, shared_from_this(),
                                                     cluster, cancelRequest)));

   return sendRequestImpl(cluster, request, onResponse, onError, onComplete, false);
}

Error PluginManager::sendRequest(const std::string& cluster, const JobResourceUtilizationRequest& request,
                                 StreamCancellationHandle* pCancelHandle,
                                 JobResourceUtilizationResponseHandler onResponse,
                                 ErrorResponseHandler onError, OnCompleteHandler onComplete)
{
   JobResourceUtilizationRequest cancelRequest(request.requestId,
                                               request.requestUsername,
                                               request.username,
                                               request.encodedJobId,
                                               request.jobId,
                                               true);

   pCancelHandle->reset(new StreamHandle(boost::bind(&PluginManager::sendCancelRequest,
                                                     shared_from_this(), cluster, cancelRequest)));

   return sendRequestImpl(cluster, request, onResponse, onError, onComplete, false);
}

Error PluginManager::sendRequest(const std::string& cluster, const JobNetworkRequest& request,
                                 JobNetworkResponseHandler onResponse, ErrorResponseHandler onError,
                                 OnCompleteHandler onComplete)
{
   return sendRequestImpl(cluster, request, onResponse, onError, onComplete, true);
}

Error PluginManager::sendRequest(const std::string& cluster, const ClusterInfoRequest& request,
                                 ClusterInfoResponseHandler onResponse, ErrorResponseHandler onError,
                                 OnCompleteHandler onComplete)
{
   return sendRequestImpl(cluster, request, onResponse, onError, onComplete, true);
}

void PluginManager::sendCancelRequest(const std::string& cluster, const PluginRequest& request)
{
   util::debugLog([&]{return "Canceling stream for request " +
                             safe_convert::numberToString(request.requestId) +
                             " and cluster " + cluster;});

   // we obtain the shared lock here for the entirety of the send
   // this is to ensure we don't shut down while sending this cancel request
   boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);
   if (stopping_) return;

   std::vector<boost::shared_ptr<Plugin> > plugins;

   if (cluster == "*")
   {
      // get all plugins
      BOOST_FOREACH(const PluginMap::value_type& value, plugins_)
      {
         plugins.push_back(value.second);
      }
   }
   else
   {
      // get specific plugin
      boost::shared_ptr<Plugin> plugin = getPlugin(sharedLock, cluster);
      if (!plugin)
      {
         util::debugLog([&]{return "Canceling of stream for request " +
                                   safe_convert::numberToString(request.requestId) +
                                   " canceled because no plugin was available for cluster " + cluster;});
         return;
      }

      plugins.push_back(plugin);
   }

   // send the request to each plugin
   BOOST_FOREACH(const boost::shared_ptr<Plugin>& plugin, plugins)
   {
      plugin->sendRequest(request);
   }

   sharedLock.unlock();

   // remove original callbacks as they are no longer needed
   consumeCallbacks(request.requestId);

   // remove request from outstanding requests
   BOOST_FOREACH(const boost::shared_ptr<Plugin>& plugin, plugins)
   {
      removeOutstandingRequest(request.requestId, plugin->name());
   }
}

Error PluginManager::sendRequestImpl(const std::string& cluster, const PluginRequest& request,
                                     ResponseCallback callback, ErrorResponseHandler onError,
                                     OnCompleteHandler onComplete, bool timeRequest)
{
   // determine which plugins we should send the request to
   std::vector<std::string> clusters;
   std::vector<boost::shared_ptr<Plugin> > plugins;

   if (cluster == "*")
   {
      // send this request to all plugins
      // copy the map - this is fairly cheap and allows us to safely
      // capture the state of the plugins and then release the lock
      // before attempting to send the request which again acquires the lock
      // (we cannot recursively acquire the lock or deadlock will occur)
      boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);
      PluginMap mapCopy = plugins_;
      sharedLock.unlock();

      if (mapCopy.size() == 0)
      {
         // all clusters are currently down for whatever reason
         // return a service unavailable error
         return systemError(status::ServiceUnavailable,
                            "Clusters are currently unavailable. Please try again later.",
                            ERROR_LOCATION);
      }

      BOOST_FOREACH(const PluginMap::value_type& value, mapCopy)
      {
         // if the user isn't allowed access to this particular cluster
         // then skip it - we only consider this a failure if they
         // are not allowed to access any cluster
         if (isUserAllowedAccess(request.username, value.first))
         {
            clusters.push_back(value.first);
            plugins.push_back(value.second);
         }
      }
   }
   else
   {
      // check to see if we have a plugin for this particular job's cluster
      boost::shared_ptr<Plugin> plugin = getPlugin(cluster);
      if (!plugin)
      {
         // determine if the cluster should exist or is just unavailable
         if (pluginState_.find(cluster) == pluginState_.end())
            return systemError(status::NotFound, "Cluster does not exist", ERROR_LOCATION);
         else
            return systemError(status::ServiceUnavailable,
                               "Cluster is currently unavailable. Please try again later.",
                               ERROR_LOCATION);
      }

      if (isUserAllowedAccess(request.username, cluster))
      {
         clusters.push_back(cluster);
         plugins.push_back(plugin);
      }
   }

   // if the clusters array is empty, that means we don't have access to
   // any of them (for multi-cluster request), or to the particular request cluster
   // ( for single-cluster request) - return permission error
   if (clusters.size() == 0)
      return systemError(status::Forbidden, "Access denied", ERROR_LOCATION);

   // insert the specified callback and error handler into the callbacks map
   insertCallbackInfo(request.requestId, callback, onError, onComplete, clusters, timeRequest);

   // send the request to each plugin
   BOOST_FOREACH(const boost::shared_ptr<Plugin>& plugin, plugins)
   {
      plugin->sendRequest(request);
   }

   return Success();
}

bool PluginManager::isUserAllowedAccess(const std::string& user, const std::string& cluster)
{
   static std::string adminUser = std::string("*");
   if (user == adminUser) return true;

   auto iter = clusterGroups_.find(cluster);
   if (iter == clusterGroups_.end())
      return false; // if this cluster isn't in the map, just deny access. this should never happen

   const std::set<std::string>& allowedGroups = iter->second;
   if (allowedGroups.size() == 0)
      return true;

   // get the user object from the supplied username
   core::system::User userHandle;
   Error error = core::system::User::getUserFromIdentifier(user, userHandle);
   if (error)
   {
      // if the user object does not exist return access denied and log the error
      LOG_ERROR(error);
      return false;
   }

   // check to see if this user belongs to one of the allowed groups
   bool accessAllowed = false;
   BOOST_FOREACH(const std::string& group, allowedGroups)
   {
      error = core::system::userBelongsToGroup(userHandle, group, &accessAllowed);
      if (error)
         LOG_ERROR(error);

      if (accessAllowed)
         return true;
   }

   return false;
}

template<typename HandlerType, typename ResponseType>
void PluginManager::CallbackVisitor::handleStreamResponse(const HandlerType& handler, ResponseType response)
{
   int seqId = response->seqId;
   ResponseType lastWritten = writeStreamResponse(seqId, handler, response);

   if (lastWritten && lastWritten->complete)
   {
      // clean up callback/state information for the request
      parent.removeOutstandingRequest(requestId, cluster->name());
      parent.consumeCallbacks(requestId);

      // notify listener that stream is complete
      if (callbackInfo->onComplete)
         callbackInfo->onComplete();
   }
}

int PluginManager::CallbackVisitor::getStreamSequence(boost::shared_ptr<MultiStreamResponse> response)
{
   auto findPredicate = [&](const StreamSequence& seq)
   {
      return seq.requestId == requestId;
   };

   // get the stream sequence belonging to this request/response pair
   std::vector<StreamSequence>::iterator iter =
         std::find_if(response->sequences.begin(), response->sequences.end(), findPredicate);

   if (iter == response->sequences.end())
   {
      // this should not happen, but if it does just log an error and return the minimum stream sequence
      // this will cause this stream sequence to be discarded for this request
      // this is desired behavior since somehow our request id is not in the sequences anyway
      LOG_ERROR_MESSAGE("Attempted to handle stream response that has no matching sequence for request " +
                        safe_convert::numberToString(requestId));
      return 0;
   }

   return (*iter).seqId;
}

template<>
void PluginManager::CallbackVisitor::handleStreamResponse(const JobStatusResponseHandler& handler,
                                                          boost::shared_ptr<JobStatusResponse> response)
{
   writeStreamResponse(getStreamSequence(
                          boost::static_pointer_cast<MultiStreamResponse>(response)), handler, response);

   // no cleanup is done as this stream type is only ever canceled
   // due to the user stopping the stream
}

template<>
void PluginManager::CallbackVisitor::
handleStreamResponse(const JobResourceUtilizationResponseHandler& handler,
                     boost::shared_ptr<JobResourceUtilizationResponse> response)
{
   boost::shared_ptr<JobResourceUtilizationResponse> lastWritten =
         writeStreamResponse(getStreamSequence(
                                boost::static_pointer_cast<MultiStreamResponse>(response)),
                             handler, response);

   if (lastWritten && lastWritten->complete)
   {
      // clean up callback/state information for the request
      parent.removeOutstandingRequest(requestId, cluster->name());
      parent.consumeCallbacks(requestId);

      // notify listener that stream is complete
      if (callbackInfo->onComplete)
         callbackInfo->onComplete();
   }
}

// returns the latest response message written
// if the message is only buffered, an empty ptr is returned
// if multiple messages are flushed (because previous onces were buffered)
// then the last message to be written is returned
template<typename HandlerType, typename ResponseType>
ResponseType PluginManager::CallbackVisitor::writeStreamResponse(int seqId,
                                                                 HandlerType& handler,
                                                                 ResponseType response)
{
   ResponseType lastWritten;

   // acquire exclusive access to this particular stream listener
   // this is to ensure total ordering of responses when invoking
   // the listener's callback
   boost::unique_lock<boost::mutex> lock(callbackInfo->streamMutex);

   // determine what the next expected sequence number is for this
   // particular plugin/cluster
   PluginManager::CallbackInfo::SeqIdMap::iterator seqIter =
         callbackInfo->nextExpectedSeqIdMap.find(cluster->name());
   if (seqIter == callbackInfo->nextExpectedSeqIdMap.end())
   {
      // we haven't received a response from this cluster yet, so create an entry
      // to track the sequence id
      seqIter = callbackInfo->nextExpectedSeqIdMap.insert(std::make_pair(cluster->name(), 1)).first;
   }
   int& nextExpectedSeqId = seqIter->second;

   // fetch the correct stream buffer based on the plugin this message was received from
   PluginManager::CallbackInfo::StreamBufferMap::iterator buffIter =
         callbackInfo->streamBufferMap.find(cluster->name());
   if (buffIter == callbackInfo->streamBufferMap.end())
   {
      // no entry yet for this plugin
      // set up the buffer map
      buffIter = callbackInfo->streamBufferMap.insert(
               std::make_pair(cluster->name(), PluginManager::CallbackInfo::StreamBuffer())).first;
   }
   PluginManager::CallbackInfo::StreamBuffer& streamBuffer = buffIter->second;

   if (seqId < nextExpectedSeqId)
   {
      // if this sequence is lower than expected, just discard

      lock.unlock();

      util::debugLog([&]{return "Received stream sequence " +
                                safe_convert::numberToString(seqId) +
                                " which is lower than expected sequence " +
                                safe_convert::numberToString(nextExpectedSeqId) +
                                " for request " +
                                safe_convert::numberToString(requestId);});
   }
   else if (seqId > nextExpectedSeqId)
   {
      // we've received an out-of-order stream message
      // buffer it so that it can be delivered correctly
      // when the correct "expected message" is processed
      streamBuffer.insert(std::make_pair(seqId, boost::static_pointer_cast<PluginResponse>(response)));
   }
   else
   {
      // this is the next message in the sequence, so deliver it and any sequential buffered messages
      handler(response);
      lastWritten = response;
      ++nextExpectedSeqId;

      for (PluginManager::CallbackInfo::StreamBuffer::iterator iter = streamBuffer.begin();
           iter != streamBuffer.end();)
      {
         // keep iterating until we no longer are at the next expected message
         if (iter->first == nextExpectedSeqId)
         {
            lastWritten = boost::static_pointer_cast<typename ResponseType::element_type>(iter->second);
            handler(lastWritten);

            ++nextExpectedSeqId;

            // erase the buffered response after invoking the handler
            iter = streamBuffer.erase(iter);
         }
         else
            break;
      }
   }

   return lastWritten;
}

void PluginManager::CallbackVisitor::operator()(JobStateResponseHandler handler)
{
   if(response->messageType() != ResponseType::JobStateResponse)
   {
      handleInvalidResponseError(ResponseType::JobStateResponse);
      return;
   }

   parent.removeOutstandingRequest(requestId, cluster->name());
   handler(boost::static_pointer_cast<JobStateResponse>(response));
}

void PluginManager::CallbackVisitor::operator()(ClusterInfoResponseHandler handler)
{
   if (response->messageType() != ResponseType::ClusterInfoResponse)
   {
      handleInvalidResponseError(ResponseType::ClusterInfoResponse);
      return;
   }

   parent.removeOutstandingRequest(requestId, cluster->name());

   // add additional plugin-specific information to the cluster info request
   // this is added here instead of coming directly from the plugin because
   // the framework itself knows the names and types of the plugins,
   // unlike the plugins themselves (since they have arbitrary names)
   response->data["name"] = cluster->name();
   response->data["type"] = cluster->type();
   handler(boost::static_pointer_cast<ClusterInfoResponse>(response));
}

void PluginManager::CallbackVisitor::operator()(JobStatusResponseHandler handler)
{
   if(response->messageType() != ResponseType::JobStatusResponse)
   {
      handleInvalidResponseError(ResponseType::JobStatusResponse);
      return;
   }

   // this request streams indefinitely
   // we only perform cleanup when the caller tells us to
   boost::shared_ptr<JobStatusResponse> streamResponse =
         boost::static_pointer_cast<JobStatusResponse>(response);

   handleStreamResponse(handler, streamResponse);
}

void PluginManager::CallbackVisitor::operator()(JobControlResponseHandler handler)
{
   if(response->messageType() != ResponseType::JobControlResponse)
   {
      handleInvalidResponseError(ResponseType::JobControlResponse);
      return;
   }

   parent.removeOutstandingRequest(requestId, cluster->name());
   handler(boost::static_pointer_cast<JobControlResponse>(response));
}

void PluginManager::CallbackVisitor::operator()(JobOutputResponseHandler handler)
{
   if(response->messageType() != ResponseType::JobOutputResponse)
   {
      handleInvalidResponseError(ResponseType::JobOutputResponse);
      return;
   }

   boost::shared_ptr<JobOutputResponse> streamResponse =
         boost::static_pointer_cast<JobOutputResponse>(response);

   handleStreamResponse(handler, streamResponse);
}

void PluginManager::CallbackVisitor::operator()(JobResourceUtilizationResponseHandler handler)
{
   if(response->messageType() != ResponseType::JobResourceUtilizationResponse)
   {
      handleInvalidResponseError(ResponseType::JobResourceUtilizationResponse);
      return;
   }

   boost::shared_ptr<JobResourceUtilizationResponse> streamResponse =
         boost::static_pointer_cast<JobResourceUtilizationResponse>(response);

   handleStreamResponse(handler, streamResponse);
}

void PluginManager::CallbackVisitor::operator()(JobNetworkResponseHandler handler)
{
   if(response->messageType() != ResponseType::JobNetworkResponse)
   {
      handleInvalidResponseError(ResponseType::JobNetworkResponse);
      return;
   }

   parent.removeOutstandingRequest(requestId, cluster->name());
   handler(boost::static_pointer_cast<JobNetworkResponse>(response));
}

void PluginManager::CallbackVisitor::handleInvalidResponseError(int expectedResponseType)
{
   parent.cancelTimers(callbackInfo->requestTimers);
   parent.removeOutstandingRequest(requestId, cluster->name());
   parent.consumeCallbacks(requestId);

   int messageType = response->messageType();
   Error err = systemError(boost::system::errc::protocol_error,
                           "Invalid message type " +
                           safe_convert::numberToString(messageType) +
                           " received for request " +
                           safe_convert::numberToString(requestId) +
                           " but expected message type " +
                           safe_convert::numberToString(expectedResponseType),
                           ERROR_LOCATION);
   LOG_ERROR(err);

   boost::shared_ptr<ErrorResponse> er(
            new ErrorResponse(requestId, response->responseId, ResponseError::InvalidResponse,
                              err.getProperty("description")));

   // notify listener of error
   if (callbackInfo->onError)
      callbackInfo->onError(er);
}

void PluginManager::onResponse(int instanceCounter,
                               const boost::shared_ptr<Cluster>& cluster,
                               boost::shared_ptr<PluginResponse> response)
{
   const std::string& pluginName = cluster->name();

   // check to make sure this response comes from the latest plugin
   // if not, we don't care about it (as it is stale)
   if (!instanceCounterIsCurrent(pluginName, instanceCounter))
      return;

   // stamp the response with the cluster from which it came
   response->cluster = pluginName;

   // determine which request callbacks correspond to this response
   std::vector<uint64_t> requestIds;
   switch(response->messageType())
   {
      case ResponseType::ClusterInfoResponse:
      case ResponseType::JobStateResponse:
      case ResponseType::JobOutputResponse:
      case ResponseType::JobControlResponse:
      case ResponseType::JobNetworkResponse:
      {
         requestIds.push_back(response->requestId);
         break;
      }
      case ResponseType::JobStatusResponse:
      case ResponseType::JobResourceUtilizationResponse:
      {
         boost::shared_ptr<MultiStreamResponse> streamResponse =
               boost::static_pointer_cast<MultiStreamResponse>(response);

         auto appendRequestIds = [&](StreamSequence sequence)
         {
            requestIds.push_back(sequence.requestId);
         };

         std::for_each(streamResponse->sequences.begin(), streamResponse->sequences.end(), appendRequestIds);
         break;
      }
      case ResponseType::ErrorResponse:
      {
         // no need to visit - directly call the error handler
         boost::shared_ptr<ErrorResponse> error = boost::static_pointer_cast<ErrorResponse>(response);
         uint64_t requestId = error->requestId;
         boost::shared_ptr<CallbackInfo> callbackInfo = consumeCallbacks(requestId);
         if (!callbackInfo)
         {
            util::debugLog([&]{return "Received error response for unregistered callback with id " +
                                       safe_convert::numberToString(requestId);});
            return;
         }
         else
         {
            cancelTimers(callbackInfo->requestTimers);
            removeOutstandingRequest(requestId, pluginName);

            if (callbackInfo->onError)
               callbackInfo->onError(error);
            return;
         }
         break;
      }
      default:
         int messageType = response->messageType();
         LOG_ERROR_MESSAGE("Invalid message type received: " +
                           safe_convert::numberToString(messageType));
         return;
   }

   // service all request callbacks for the requests that this response matches
   // note that the callbacks are called serially here - this is a potential place for optimization
   // because if a response matches many different requests, it would be faster to post them to the
   // thread pool instead of working on them serially - however, this case should not be common -
   // this thread of execution is already on the thread pool (as each response is posted individually),
   // so we need not make that optimization unless it turns out that there is a lot of request collapsing
   BOOST_FOREACH(const uint64_t& requestId, requestIds)
   {
      boost::shared_ptr<CallbackInfo> callbackInfo = fetchCallbacks(requestId);
      if (!callbackInfo)
      {
         util::debugLog([&]{return "Received response for unregistered callback with id " +
                                   safe_convert::numberToString(requestId);});
         continue;
      }

      // cancel request timer (if it exists)
      cancelTimer(callbackInfo->requestTimers, pluginName);

      // create and call a visitor which will handle invoking
      // the callback with the correct message pointer type
      CallbackVisitor visitor(*this, requestId, cluster, response, callbackInfo);
      boost::apply_visitor(visitor, callbackInfo->onResponse);

      // increment response count
      // if it is equal to the number of timers that were made for this request,
      // then this request is complete, so delete the callbacks
      // this only occurs in the non-streaming request case (as streaming requests do not have timeouts)
      bool responseComplete = false;
      if (callbackInfo->clusterResponses.fetch_add(1) + 1 == callbackInfo->requestTimers.size())
         responseComplete = true;

      if (responseComplete)
      {
         // clean up
         consumeCallbacks(requestId);

         // notify caller that request/response is complete
         if (callbackInfo->onComplete)
            callbackInfo->onComplete();
      }
   }
}

void PluginManager::onRequestTimer(const boost::system::error_code& ec, uint64_t requestId,
                                   const std::string& cluster)
{
   // if the timer was canceled (response successfully received), do nothing
   if (ec == boost::asio::error::operation_aborted)
      return;

   // fetch the request callbacks
   boost::shared_ptr<CallbackInfo> callbackInfo = consumeCallbacks(requestId);
   if (!callbackInfo)
   {
      // this likely indicates that we timed out at the exact time the actual response came in
      // just log and return
      util::debugLog([&]{return "Request timedout for unregistered callback with id " +
                                safe_convert::numberToString(requestId);});
      return;
   }

   LOG_ERROR_MESSAGE("Request timed out for request id: " +
                     safe_convert::numberToString(requestId) +
                     ", cluster: " + cluster);

   if (!callbackInfo->onError) return;

   // invoke the error callback to inform the requestor that the request timed out
   boost::shared_ptr<ErrorResponse> er(
            new ErrorResponse(requestId, 0, ResponseError::Timeout,
                              "No response received from cluster " +
                              cluster + " within timeout"));

   callbackInfo->onError(er);
}

void PluginManager::onHeartbeatFailure(int instanceCounter, const boost::shared_ptr<Cluster>& cluster)
{
   const std::string& pluginName = cluster->name();
   LOG_ERROR_MESSAGE("Plugin " + pluginName + " failed to heartbeat. Attempting to restart...");

   // check to make sure this callback comes from the lates plugin
   // if not, we don't care about it (as it is stale)
   if (!instanceCounterIsCurrent(pluginName, instanceCounter))
      return;

   if (!restartPlugin(cluster) && hasNoPlugins() && onTotalFailure_)
   {
      // all of our plugins have failed. signal total failure
      ioService_.post([this]{onTotalFailure_();});
   }
}

void PluginManager::onError(int instanceCounter, const boost::shared_ptr<Cluster>& cluster, const core::Error& error)
{
   const std::string& pluginName = cluster->name();

   // check to make sure this callback comes from the lates plugin
   // if not, we don't care about it (as it is stale)
   if (!instanceCounterIsCurrent(pluginName, instanceCounter))
      return;

   LOG_ERROR(error);
   LOG_ERROR_MESSAGE("Plugin " + pluginName + " received an error. Attempting to restart...");

   if (!restartPlugin(cluster) && hasNoPlugins() && onTotalFailure_)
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
      util::debugLog([&]{return "Received exit event for unavailable plugin: " + pluginName;});
      return;
   }

   // check to see if we are in the process of stopping
   bool stopping = stopping_.load();
   if (stopping)
   {
      // we are stopping - we do not care that this plugin has exited as it was likely on purpose
      // simply remove it from the map
      removePlugin(pluginName);

      checkAndNotifyIfStopComplete();
   }
   else
   {
      // check to make sure this callback comes from the latest plugin
      // if not, we don't care about it (as it is stale)
      if (!instanceCounterIsCurrent(pluginName, instanceCounter))
         return;

      // this is a legitimate premature exit, so restart the plugin
      LOG_ERROR_MESSAGE("Plugin " + pluginName + " exited with code " +
                        safe_convert::numberToString(exitCode) + " prematurely. Attemping to restart...");

      if (!restartPlugin(cluster) && hasNoPlugins() && onTotalFailure_)
      {
         // all of our plugins have failed. signal total failure if we aren't stopping
         // if we are already in the process of stopping, this signal does not matter
         if (!stopping_.load())
            ioService_.post([this]{onTotalFailure_();});
      }
   }
}

bool PluginManager::restartPlugin(const boost::shared_ptr<Cluster>& cluster)
{
   const std::string& pluginName = cluster->name();

   // mark that this plugin is being restarted
   boost::shared_ptr<PluginState> state = pluginState_[pluginName];
   if (!state)
   {
      // this should not happen - the pointer should be guaranteed to exist
      LOG_ERROR_MESSAGE("Attempted to restart plugin " + pluginName +
                        " that contains no PluginState information");
      return false;
   }

   bool isRestarting = state->isRestarting.exchange(true);
   if (isRestarting)
   {
      // another thread has already started to restart this plugin
      // simply return
      util::debugLog([&]{return "Not restarting plugin " +
                                pluginName + " because another thread got here first";});
      return true;
   }

   // retrieve the plugin object that we need to stop
   boost::shared_ptr<Plugin> plugin = getPlugin(pluginName);
   if (!plugin)
   {
      LOG_ERROR_MESSAGE("Could not restart unknown plugin: " + pluginName);
      return false;
   }

   // do not bother restarting the plugin if we are stopping
   if (stopping_.load())
   {
      util::debugLog([&]{return "Not restarting plugin " +
                                pluginName + " because the PluginManager is stopping";});

      removePlugin(pluginName);
      checkAndNotifyIfStopComplete();

      return true;
   }

   // remove the plugin from the map so it cannot be used in its invalid state
   boost::unique_lock<boost::shared_mutex> lock(mutex_);
   plugins_.erase(pluginName);

   // update status - because at least one plugin is down, we are in yellow status
   status_.set(Status::Yellow);
   lock.unlock();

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

   // acquire upgradeable access to the mutex
   // this will prevent us from being stopped while we are trying to perform operations on the plugin
   // we do this to make sure we don't try to perform operations after this plugin manager is freed
   // we don't need to do this for public sends because it is the caller's responsibility to ensure this
   boost::upgrade_lock<boost::shared_mutex> upgradeLock(mutex_);
   if (stopping_) return true;

   // start the new plugin
   error = newPlugin->start();
   state->isRestarting.store(false);
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not restart plugin: " + pluginName +
                        " Plugin will no longer be available.");
      LOG_ERROR(error);

      // update status to red if no plugins are working
      {
         boost::upgrade_to_unique_lock<boost::shared_mutex> uniqueLock(upgradeLock);
         if (plugins_.empty())
            status_.set(Status::Red);
      }

      return false;
   }

   // do not insert the plugin if we are stopping
   if (stopping_)
   {
      util::debugLog([&]{return "Not inserting restarted plugin " +
                                pluginName + " because the PluginManager is stopping";});
      checkAndNotifyIfStopComplete(upgradeLock);

      return true;
   }

   // insert the new plugin into the map
   {
      boost::upgrade_to_unique_lock<boost::shared_mutex> uniqueLock(upgradeLock);
      insertPlugin(pluginName, newPlugin);

      // update status - we need to check to see if all plugins are running
      // if so, we need to go back to green, otherwise we stay yellow
      bool updateStatus = true;
      for (const boost::shared_ptr<Cluster>& cluster : clusters_)
      {
         if (plugins_.find(cluster->name()) == plugins_.end())
         {
            updateStatus = false;
            break;
         }
      }

      if (updateStatus)
         status_.set(Status::Green);
   }

   upgradeLock.unlock();

   LOG_INFO_MESSAGE("Successfully restarted plugin " + pluginName);
   return true;
}

boost::shared_ptr<Plugin> PluginManager::getPlugin(const std::string& name)
{
   boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);
   return getPlugin(sharedLock, name);
}

boost::shared_ptr<Plugin> PluginManager::getPlugin(const boost::shared_lock<boost::shared_mutex>& sharedLock,
                                                   const std::string& name)
{
   BOOST_ASSERT(sharedLock.owns_lock());

   PluginMap::iterator iter = plugins_.find(name);

   if (iter == plugins_.end())
      return boost::shared_ptr<Plugin>();
   else
      return iter->second;
}

void PluginManager::insertPlugin(const std::string& name, const boost::shared_ptr<Plugin>& plugin)
{
   // requires that exclusive access to the mutex is already held
   std::pair<std::string, boost::shared_ptr<Plugin> > pair(name, plugin);
   plugins_.insert(pair);
}

void PluginManager::removePlugin(const std::string& name)
{
   // acquire write access to modify the map
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);
   plugins_.erase(name);
}

void PluginManager::checkAndNotifyIfStopComplete(boost::upgrade_lock<boost::shared_mutex>& upgradeLock)
{
   BOOST_ASSERT(upgradeLock.owns_lock());
   checkAndNotifyIfStopCompleteImpl(upgradeLock);
}

void PluginManager::checkAndNotifyIfStopComplete()
{
   boost::upgrade_lock<boost::shared_mutex> upgradeLock(mutex_);
   checkAndNotifyIfStopCompleteImpl(upgradeLock);
}

void PluginManager::checkAndNotifyIfStopCompleteImpl(boost::upgrade_lock<boost::shared_mutex>& upgradeLock)
{
   // if there are no more plugins in the map, signal that we are finished stopping
   bool empty = plugins_.empty();
   if (empty)
   {
      boost::upgrade_to_unique_lock<boost::shared_mutex> uniqueLock(upgradeLock);
      stopCondition_.notify_all();
   }
}

void
PluginManager::insertCallbackInfo(uint64_t requestId, ResponseCallback callback,
                                  ErrorResponseHandler onError, OnCompleteHandler onComplete,
                                  const std::vector<std::string>& clusters, bool timeRequest)
{
   TimerMap requestTimers;

   if (timeRequest)
   {
      // if this request should be timed, construct timers for each plugin/cluster
      // this prevents missed responses from causing us to hold callbacks forever
      BOOST_FOREACH(const std::string& cluster, clusters)
      {
         TimerPtr requestTimer(new boost::asio::deadline_timer(ioService_,
                                  boost::posix_time::seconds(REQUEST_TIMEOUT_SECONDS)));
         requestTimers.insert(std::make_pair(cluster, requestTimer));
      }
   }

   boost::shared_ptr<CallbackInfo> callbackInfo(
            new CallbackInfo(callback, onError, onComplete, requestTimers));

   std::pair<uint64_t, boost::shared_ptr<CallbackInfo> > pair(requestId, callbackInfo);

   // acquire write access to modify the map/set
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);

   // insert callback info
   callbacks_.insert(pair);

   // store outstanding requests for each cluster
   BOOST_FOREACH(const std::string& cluster, clusters)
   {
      boost::shared_ptr<PluginState> state = pluginState_[cluster];
      if (state)
         state->outstandingRequests.insert(requestId);
   }

   uniqueLock.unlock();

   if (timeRequest)
   {
      // start each request timer
      BOOST_FOREACH(const TimerMap::value_type& value, requestTimers)
      {
         const std::string& cluster = value.first;
         const TimerPtr& requestTimer = value.second;
         requestTimer->async_wait(boost::bind(&PluginManager::onRequestTimer, shared_from_this(),
                                              boost::asio::placeholders::error, requestId, cluster));
      }
   }
}

bool PluginManager::hasNoPlugins()
{
   boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);
   return plugins_.empty();
}

bool PluginManager::instanceCounterIsCurrent(const std::string& pluginName, int instanceCounter)
{
   boost::shared_ptr<PluginState> state = pluginState_[pluginName];
   if (!state)
      return false;

   return (state->instanceCounter.load() == instanceCounter);
}

boost::shared_ptr<PluginManager::CallbackInfo> PluginManager::consumeCallbacks(uint64_t requestId)
{
   boost::shared_ptr<CallbackInfo> callbackInfo;

   // acquire write access to modify the map/set
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);

   CallbackMap::iterator iter = callbacks_.find(requestId);
   if (iter != callbacks_.end())
   {
      callbackInfo = iter->second;
      callbacks_.erase(iter);
   }

   return callbackInfo;
}

void PluginManager::removeOutstandingRequest(uint64_t requestId, const std::string& plugin)
{
   boost::shared_ptr<PluginState> state = pluginState_[plugin];
   if (state)
   {
      boost::unique_lock<boost::shared_mutex> lock(mutex_);
      state->outstandingRequests.erase(requestId);
   }
}

boost::shared_ptr<PluginManager::CallbackInfo> PluginManager::fetchCallbacks(uint64_t requestId)
{
   boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);

   CallbackMap::iterator iter = callbacks_.find(requestId);
   if (iter == callbacks_.end())
      return boost::shared_ptr<CallbackInfo>();

   boost::shared_ptr<CallbackInfo> info = iter->second;
   return info;
}

void PluginManager::cancelAllOutstandingRequests(const std::string& pluginName)
{
   std::set<uint64_t> requests;
   boost::shared_lock<boost::shared_mutex> sharedLock(mutex_);
   boost::shared_ptr<PluginState> state = pluginState_[pluginName];
   if (state)
      requests = state->outstandingRequests;
   sharedLock.unlock();

   BOOST_FOREACH(const uint64_t& requestId, requests)
   {
      // invoke the error callback for each request
      boost::shared_ptr<CallbackInfo> callbackInfo = consumeCallbacks(requestId);
      if (!callbackInfo)
      {
         util::debugLog([&]{return "While canceling plugin requests for plugin " +
                                    pluginName + ", no request found for id: " +
                                    safe_convert::numberToString(requestId);});
         continue;
      }

      // remove request from plugin's list of outstanding requests
      removeOutstandingRequest(requestId, pluginName);

      // cancel request timers
      cancelTimers(callbackInfo->requestTimers);

      if (!callbackInfo->onError)
         continue;

      ErrorResponseHandler handler = callbackInfo->onError;
      boost::shared_ptr<ErrorResponse> er(
               new ErrorResponse(requestId, 0, ResponseError::PluginRestarted,
                                 "The plugin is being restarted"));
      ioService_.post([er, handler]{handler(er);});
   }
}

void PluginManager::cancelTimer(const TimerMap& timers, const std::string& plugin)
{
   TimerMap::const_iterator iter = timers.find(plugin);
   if (iter == timers.end())
      return;

   iter->second->cancel();
}

void PluginManager::cancelTimers(const TimerMap& timers)
{
   BOOST_FOREACH(const TimerMap::value_type& value, timers)
   {
      const TimerPtr& timer = value.second;
      timer->cancel();
   }
}

StreamHandle::StreamHandle(const boost::function<void(void)>& cancelFunc) :
   cancelFunc_(cancelFunc)
{
}

StreamHandle::~StreamHandle()
{
   if (cancelFunc_)
      cancelFunc_();
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
