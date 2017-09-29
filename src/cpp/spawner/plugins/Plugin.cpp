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

#include <core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/Thread.hpp>

#include <spawner/plugins/Plugin.hpp>
#include <spawner/plugins/PluginResponse.hpp>
#include <spawner/Util.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

using namespace rstudio::core;
using namespace rstudio::core::system;

Plugin::Plugin(boost::asio::io_service& ioService, const boost::shared_ptr<Cluster>& cluster,
               const PluginCallbacks& callbacks) :
   ioService_(ioService), cluster_(cluster), callbacks_(callbacks)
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
   Error error = launchChildProcess(pluginFile.absolutePath());
   if (error)
      return error;

   // perform bootstrapping
   error = bootstrap();
   if (error)
      return error;

   // start heartbeating
   error = sendHeartbeat();
   if (error)
      return error;

   return Success();
}

Error Plugin::stop()
{
   return Success();
}

Error Plugin::bootstrap()
{
   return Success();
}

Error Plugin::sendHeartbeat()
{
   return Success();
}

Error Plugin::launchChildProcess(const std::string& exePath)
{
   ProcessOptions options;
   ProcessCallbacks callbacks;
   callbacks.onExit = boost::bind(&Plugin::onExit, this, _1);
   callbacks.onStdout = boost::bind(&Plugin::onStdout, this, _2);

   childProcess_.reset(new AsioAsyncChildProcess(ioService_, exePath, options));
   return childProcess_->run(callbacks);
}

void Plugin::onExit(int exitCode)
{
   LOG_INFO_MESSAGE("Plugin " + cluster_->name() +
                    " exited with code " + safe_convert::numberToString<int>(exitCode));
   if (callbacks_.onExit)
      ioService_.post([this, exitCode]{callbacks_.onExit(exitCode);});
}

void Plugin::onStdout(const std::string& output)
{
   std::vector<std::string> messages;
   Error err;

   // we lock here to ensure that whichever thread executes this callback
   // that it has the latest view of our message handler member
   LOCK_MUTEX(mutex_)
   {
      err = messageHandler_.handleBytes(output.c_str(), output.size(), &messages);
   }
   END_LOCK_MUTEX

   if (err)
   {
      if (callbacks_.onError)
         ioService_.post([this, err]{callbacks_.onError(err);});
      return;
   }

   // parse messages into response objects and deliver them
   // no ordering of messages is guaranteed as that is not necessary (each message is "stateless")
   BOOST_FOREACH(const std::string& message, messages)
   {
      json::Value val;
      if (!json::parse(message, &val) || (val.type() != json::ObjectType))
      {
         err = systemError(boost::system::errc::protocol_error,
                           "Received invalid plugin message: " + message,
                           ERROR_LOCATION);

         if (callbacks_.onError)
            ioService_.post([this, err]{callbacks_.onError(err);});
      }

      boost::shared_ptr<PluginResponse> response = PluginResponse::fromJson(val.get_obj());
      if (!response || !response->isValid())
      {
         err = systemError(boost::system::errc::protocol_error,
                           "Could not deserialize plugin message: " + message,
                           ERROR_LOCATION);

         if (callbacks_.onError)
            ioService_.post([this, err]{callbacks_.onError(err);});
      }

      if (callbacks_.onResponse)
         ioService_.post([this, response]{callbacks_.onResponse(response);});
   }
}

void Plugin::sendRequest(const PluginRequest& request)
{
   // serialize the request to JSON
   // write header and json payload
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio

