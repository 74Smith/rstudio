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

#include <boost/signal.hpp>

#include <core/Error.hpp>

#include <spawner/Cluster.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

class Plugin;
class PluginRequest;
class PluginResponse;

typedef boost::function<void(const PluginResponse&)> PluginResponseHandler;
typedef boost::function<void()> PluginEventHandler;
typedef boost::function<void(const core::Error&)> PluginErrorHandler;

// represents a plugin that provides the actual cluster-specific job spawning implementation
// more specifically, this class handles communication with the actual plugin exe
class Plugin
{
public:
   // initializes the plugin with information obtained from a cluster object
   Plugin(const boost::shared_ptr<Cluster>& cluster);

   // starts plugin executable and begins communication
   core::Error start();

   // asynchronously sends a request to the plugin executable
   void sendRequest(const PluginRequest& request);

   // events
   void addResponseHandler(PluginResponseHandler handler);
   void addExitHandler(PluginEventHandler handler);
   void addConnectionFailureHandler(PluginErrorHandler handler);
   void addMissedHeartbeatsHandler(PluginEventHandler handler);

private:
   boost::shared_ptr<Cluster> cluster_;

   // signals
   boost::signal<void(const PluginResponse&)> onResponse_;
   boost::signal<void()> onExit_;
   boost::signal<void(const core::Error&)> onConnectionFailure_;
   boost::signal<void()> onMissedHeartbeats_;
};

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_PLUGINS_PLUGIN_HPP

