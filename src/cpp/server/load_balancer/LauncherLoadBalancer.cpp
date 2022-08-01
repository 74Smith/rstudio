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

#include <core/Log.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "Config.hpp"
#include "LoadBalancer.hpp"
#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {

void syncLauncherLoadBalancerNodeState()
{
   if (!config().launcherBalancingEnabled() || !job_launcher::launcherSessionsEnabled(false))
      return;

   auto onComplete = []()
   {
      LOG_INFO_MESSAGE("Successfully synchronized load balancer node state with the Launcher.");
   };

   auto onError = [](const Error& error)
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
   };

   json::Array nodes = getAllNodes();
   Error error = job_launcher::launcherClient()->setLoadBalancerNodes(options().serverUser(),
                                                                      config().launcherBalancingCluster(),
                                                                      nodes,
                                                                      onComplete,
                                                                      onError);

}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
