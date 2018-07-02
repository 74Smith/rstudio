/*
 * ServerSpawnerParams.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <core/json/JsonRpc.hpp>

#include "ServerSpawnerParams.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace spawner {

LaunchParameters::LaunchParameters()
{
   applyDefaults();
}

LaunchParameters::LaunchParameters(const core::json::Object &params)
{
   // start with default values so that any errors/missing values get default behavior
   applyDefaults();

   // overlay with values
   json::readObject(params, 
         "cluster",         &cluster_,
         "container_image", &containerImage_);
}

void LaunchParameters::applyDefaults()
{
   cluster_ = getServerStringOption(kSpawnerDefaultCluster);
   containerImage_ = getServerStringOption(kSpawnerSessionsContainerImage);
}

std::string LaunchParameters::cluster()
{
   return cluster_;
}

std::string LaunchParameters::containerImage()
{
   return containerImage_;
}

} // namespace spawner
} // namespace server
} // namespace rstudio


