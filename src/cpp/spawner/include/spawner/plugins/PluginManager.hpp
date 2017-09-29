/*
 * PluginManager.hpp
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

#ifndef SPAWNER_PLUGINS_PLUGIN_MANAGER_HPP
#define SPAWNER_PLUGINS_PLUGIN_MANAGER_HPP

#include <boost/asio/io_service.hpp>

#include <core/Error.hpp>

#include <spawner/Cluster.hpp>
#include <spawner/plugins/Plugin.hpp>
#include <spawner/plugins/PluginRequest.hpp>
#include <spawner/plugins/PluginResponse.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

// manager class that manages various plugins and forwards requests to the correct one
class PluginManager
{
public:
   // initializes the plugin manager with the io_service that should be used to post work
   // and information about the clusters (plugins) it should manage
   PluginManager(boost::asio::io_service& ioService,
                 const std::vector<boost::shared_ptr<Cluster> >& clusters);

   // starts plugin manager which starts all of its plugins
   core::Error start();

   // stop the plugin manager and all of its plugins
   core::Error stop();

   // asynchronously sends a request to be delivered to the correct plugin
   // the PluginResponseHandler is invoked whenever a response is received
   void sendRequest(const ClusterInfoRequest& request, ClusterInfoResponseHandler onResponse);
   void sendRequest(const JobStateRequest& request, JobStateResponseHandler onResponse);
   void sendRequest(const JobControlRequest& request, JobControlResponseHandler onResponse);
   void sendRequest(const JobOutputRequest& request, JobOutputResponseHandler onResponse);
   void sendRequest(const JobResourceUtilizationRequest& request,
                    JobResourceUtilizationResponseHandler onResponse);

private:

   // plugin events
   void onHeartbeatFailure(boost::shared_ptr<Plugin> plugin);
   void onConnectionFailure(boost::shared_ptr<Plugin> plugin, const core::Error& error);
   void onExit(boost::shared_ptr<Plugin> plugin);
   void onResponse(boost::shared_ptr<Plugin> plugin, const core::Error& error);

};

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_PLUGINS_PLUGIN_MANAGER_HPP

