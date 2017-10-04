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

using namespace rstudio::core;
using namespace rstudio::core::http;

namespace rstudio {
namespace spawner {
namespace plugins {

// visitor used to properly invoke the desired resonse callback
// with the correct pointer types
struct CallbackVisitor : public boost::static_visitor<>
{
   CallbackVisitor(boost::shared_ptr<PluginResponse> response) :
      response(response) {}

   boost::shared_ptr<PluginResponse> response;

   void operator()(JobStateResponseHandler handler) const
   {
   }

   void operator()(JobControlResponseHandler handler) const
   {
   }

   void operator()(JobOutputResponseHandler handler) const
   {
   }

   void operator()(JobResourceUtilizationResponseHandler handler) const
   {
   }
};

PluginManager::PluginManager(boost::asio::io_service& ioService,
                             const std::vector<boost::shared_ptr<Cluster> >& clusters,
                             boost::function<void(void)> onTotalFailure) :
   ioService_(ioService), stopping_(false), onTotalFailure_(onTotalFailure)
{
   // construct a new plugin for each cluster and store in the plugins map
   BOOST_FOREACH(const boost::shared_ptr<Cluster>& cluster, clusters)
   {
      boost::shared_ptr<Plugin> plugin = createPlugin(cluster);
      std::pair<std::string, boost::shared_ptr<Plugin> > pair(cluster->name(), plugin);
      plugins_.insert(pair);

      std::pair<std::string, boost::shared_ptr<Cluster> > clusterPair(cluster->name(), cluster);
      clusters_.insert(clusterPair);
   }
}

boost::shared_ptr<Plugin> PluginManager::createPlugin(const boost::shared_ptr<Cluster>& cluster)
{
   PluginCallbacks callbacks;
   callbacks.onResponse = boost::bind(&PluginManager::onResponse, this, cluster, _1);
   callbacks.onMissedHeartbeats = boost::bind(&PluginManager::onHeartbeatFailure, this, cluster);
   callbacks.onExit = boost::bind(&PluginManager::onExit, this, cluster, _1);
   callbacks.onError = boost::bind(&PluginManager::onError, this, cluster, _1);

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
         LOG_ERROR_MESSAGE("Could not start plugin " + value.first);
         return error;
      }
   }

   return Success();
}

void PluginManager::stop()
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
}

Error PluginManager::sendRequest(const SubmitJobRequest& request, JobStateResponseHandler onResponse)
{
   return sendRequestImpl(request.cluster, request, onResponse);
}

Error PluginManager::sendRequest(const JobStateRequest& request,
                                 JobStateResponseHandler onResponse)
{
   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse);
}

Error PluginManager::sendRequest(const JobControlRequest& request, JobControlResponseHandler onResponse)
{
   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse);
}

Error PluginManager::sendRequest(const JobOutputRequest& request, JobOutputResponseHandler onResponse)
{
   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse);
}

Error PluginManager::sendRequest(const JobResourceUtilizationRequest& request,
                                 JobResourceUtilizationResponseHandler onResponse)
{
   std::string cluster;
   std::string realId;
   if (!decodeJobId(request.jobId, &cluster, &realId))
   {
      // invalid ID specified - return not found
      return systemError(status::NotFound, "Invalid Job ID", ERROR_LOCATION);
   }

   return sendRequestImpl(cluster, request, onResponse);
}

Error PluginManager::sendRequestImpl(const std::string& cluster, const PluginRequest& request,
                                     ResponseCallback callback)
{
   // check to see if we have a plugin for this particular job's cluster
   boost::shared_ptr<Plugin> plugin = getPlugin(cluster);
   if (!plugin)
   {
      // no cluster found for the job - return not found
      return systemError(status::NotFound, "Unknown Job ID", ERROR_LOCATION);
   }

   // insert the specified callback into the callbacks map
   insertCallback(request.requestId, callback);
   plugin->sendRequest(request);

   return Success();
}

void PluginManager::onResponse(const boost::shared_ptr<Cluster>& cluster,
                               boost::shared_ptr<PluginResponse> response)
{
   if (!response->isValid())
      LOG_ERROR_MESSAGE("Received invalid response for plugin " + cluster->name());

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

void PluginManager::onExit(const boost::shared_ptr<Cluster>& cluster, int exitCode)
{
   const std::string& pluginName = cluster->name();

   // retrieve the plugin object that this exit event was fired for
   boost::shared_ptr<Plugin> plugin = getPlugin(pluginName);
   if (!plugin)
   {
      LOG_ERROR_MESSAGE("Received exit event for unknown plugin: " + pluginName);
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
   removePlugin(pluginName);

   // stop the plugin and attempt to restart it
   Error error = plugin->stop();
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not stop plugin during restart: " + pluginName);
      LOG_ERROR(error);
   }

   // recreate the plugin
   plugin = createPlugin(cluster);

   // start the plugin
   error = plugin->start();
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not restart plugin: " + pluginName +
                        " Plugin will no longer be available.");
      LOG_ERROR(error);

      return false;
   }

   // insert plugin into map
   insertPlugin(pluginName, plugin);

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
   uniqueLock.lock();
   plugins_.insert(pair);
   uniqueLock.unlock();
}

void PluginManager::removePlugin(const std::string& name)
{
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);
   plugins_.erase(name);
}

void PluginManager::insertCallback(uint64_t requestId, ResponseCallback callback)
{
   std::pair<uint64_t, ResponseCallback> pair(requestId, callback);

   // acquire write access to modify the map
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);
   uniqueLock.lock();
   callbacks_.insert(pair);
   uniqueLock.unlock();
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
