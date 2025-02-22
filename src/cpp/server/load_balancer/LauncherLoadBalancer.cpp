/*
 * LauncherLoadBalancer.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "LauncherLoadBalancer.hpp"

#include <core/ExponentialBackoff.hpp>
#include <core/Log.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>

#include <server/ServerObject.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "Config.hpp"
#include "LoadBalancer.hpp"
#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {

namespace {

void syncLoadBalancerState()
{
   auto syncState = [](ExponentialBackoffPtr pBackoff)
   {
      auto onError = [=](const Error&)
      {
         // keep retrying on error
         if (!pBackoff->next())
            LOG_INFO_MESSAGE("Could not resync Launcher load balancer node state after Launcher connection error");
      };
      auto onSuccess = []() {};

      syncLauncherLoadBalancerNodeState(onSuccess, onError);
   };

   // since this synchronization is best effort, we do not retry indefinitely
   ExponentialBackoffPtr pBackoff =
         boost::make_shared<ExponentialBackoff>(server::server()->ioContext(),
                                                boost::posix_time::milliseconds(100),
                                                boost::posix_time::milliseconds(5000),
                                                30,
                                                syncState);
   pBackoff->next();
}

} // anonymous namespace

void monitorLauncher()
{
   if (!job_launcher::launcherSessionsEnabled(false))
      return;

   auto startStream = [=](ExponentialBackoffPtr pBackoff)
   {
      auto onError = [=](const Error& error)
      {
         // keep trying to reconnect on error
         if (!pBackoff->next())
            boost::asio::post(server::server()->ioContext(), monitorLauncher);
      };

      auto onConnect = [=]()
      {
         LOG_INFO_MESSAGE("Successfully connected to Launcher status stream");

         // connection successful - synchronize node state with Launcher
         pBackoff->reset();
         syncLoadBalancerState();
      };

      auto onJobStatus = [=](const json::Object& jobStatus)
      {
         if (jobStatus.isEmpty())
         {
            LOG_INFO_MESSAGE("Launcher status stream ended");

            // status stream ended - reconnect
            if (!pBackoff->next())
               boost::asio::post(server::server()->ioContext(), monitorLauncher);

            return false;
         }

         return true;
      };

      Error error = job_launcher::launcherClient()->getJobsStatus(options().serverUser(),
                                                                  onJobStatus,
                                                                  onError,
                                                                  nullptr,
                                                                  onConnect);
      if (error)
      {
         log::logErrorAsInfo(error);
         if (!pBackoff->next())
            boost::asio::post(server::server()->ioContext(), monitorLauncher);
      }
   };

   // connect (and reconnect) to the status stream essentially indefinitely
   // if we use up the maximum amount of retries (which is possible with a 32 bit counter)
   // then we will simply reinvoke this function to begin again
   ExponentialBackoffPtr pBackoff =
         boost::make_shared<ExponentialBackoff>(server::server()->ioContext(),
                                                boost::posix_time::milliseconds(100),
                                                boost::posix_time::milliseconds(5000),
                                                std::numeric_limits<unsigned int>::max() - 1,
                                                startStream);
   pBackoff->next();
}

void syncLauncherLoadBalancerNodeState(const boost::function<void()>& onSuccess,
                                       const http::ErrorHandler& onError)
{
   if (!config().launcherBalancingEnabled() || !job_launcher::launcherSessionsEnabled(false))
      return;

   // Only send the online nodes to the job launcher so it's not using stale nodes, encurring overhead
   // and so there's a clear signal when a node has gone away so it can cull active jobs
   json::Array nodes = nodeListToJson(config().onlineNodes(true), config().cluster().getProtocolAsString());

   auto onComplete = [=]()
   {
      LOG_DEBUG_MESSAGE("Successfully updated load balancer nodes: " + nodes.writeFormatted());

      if (onSuccess)
         onSuccess();
   };

   auto errHandler = [=](const Error& error)
   {
      int statusCode = safe_convert::stringTo(error.getProperty("statusCode"), 0);
      if (statusCode == http::status::Conflict)
      {
         Error err = error;
         err.addOrUpdateProperty("description",
                                 "Could not sync load balancer node state with the Launcher."
                                    " The Launcher is configured with multiple Local Clusters and"
                                    " it is ambiguous which one should be used to provide session load"
                                    " balancing. Set the " kLauncherBalancingCluster " property to specify which should be used.");
         LOG_ERROR(err);
      }
      else
      {
         Error err = error;
         err.addOrUpdateProperty("description",
                                 "Could not sync load balancer node state with the Launcher because"
                                    " it returned an unexpected status code.");
         LOG_ERROR(err);

      }

      if (onError)
         onError(error);
   };

   Error error = job_launcher::launcherClient()->setLoadBalancerNodes(options().serverUser(),
                                                                      config().launcherBalancingCluster(),
                                                                      nodes,
                                                                      onComplete,
                                                                      errHandler);
   
   // Since we're re-syncing with the Launcher, refresh our cluster cache
   job_launcher::initializeClusterCache(options().serverUser());
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
