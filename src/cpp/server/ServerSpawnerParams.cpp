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

   // read values
   json::Array constraints;
   json::Array limits;
   json::readObject(params, 
         "cluster",               &cluster_,
         "container_image",       &containerImage_,
         "resource_limits",       &limits,
         "placement_constraints", &constraints);

   // convert values to types
   for (size_t i = 0; i < limits.size(); i++)
   {
      // ignore non-objects
      if (limits[i].type() != json::ObjectType)
         continue;

      rstudio::spawner::impls::ResourceLimit limit;
      Error error = rstudio::spawner::impls::ResourceLimit::fromJson(
            limits[i].get_obj(), &limit);
      if (!error)
         limits_.push_back(limit);
   }
   
   for (size_t i = 0; i < constraints.size(); i++)
   {
      if (constraints[i].type() != json::ObjectType)
         continue;

      rstudio::spawner::impls::PlacementConstraint constraint;
      Error error = rstudio::spawner::impls::PlacementConstraint::fromJson(
            constraints[i].get_obj(), &constraint);
      if (!error)
         constraints_.push_back(constraint);
   }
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

std::vector<rstudio::spawner::impls::PlacementConstraint> LaunchParameters::constraints()
{
   return constraints_;
}

std::vector<rstudio::spawner::impls::ResourceLimit> LaunchParameters::limits()
{
   return limits_;
}


} // namespace spawner
} // namespace server
} // namespace rstudio


