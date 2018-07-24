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

json::Object LaunchParameters::toJson() const
{
   json::Object result;
   result["cluster"] = cluster_;
   result["container_image"] = containerImage_;
   result["name"] = name_;

   json::Array constraintsArray;
   for (const rstudio::spawner::impls::PlacementConstraint& constraint : constraints_)
   {
      constraintsArray.push_back(constraint.toJson());
   }
   result["placement_constraints"] = constraintsArray;

   json::Array limitsArray;
   for (const rstudio::spawner::impls::ResourceLimit& limit : limits_)
   {
      limitsArray.push_back(limit.toJson());
   }
   result["resource_limits"] = limitsArray;

   return result;
}

Error LaunchParameters::fromJson(const core::json::Object &params, LaunchParameters *pOut)
{
   // read values
   json::Array constraints;
   json::Array limits;
   Error error = json::readObject(params, 
         "cluster",               &(pOut->cluster_),
         "container_image",       &(pOut->containerImage_),
         "name",                  &(pOut->name_),
         "resource_limits",       &limits,
         "placement_constraints", &constraints);

   if (error)
      return error;

   error = json::getOptionalParam(params, "container_image", std::string(), &(pOut->containerImage_));
   if (error)
      return error;

   // convert values to types
   for (size_t i = 0; i < limits.size(); i++)
   {
      // ignore non-objects
      if (limits[i].type() != json::ObjectType)
      {
         std::stringstream oss;
         json::write(limits[i], oss);
         LOG_ERROR_MESSAGE("Unexpected JSON value '" + oss.str() + "' in resource limits.");
         continue;
      }

      rstudio::spawner::impls::ResourceLimit limit;
      Error error = rstudio::spawner::impls::ResourceLimit::fromJson(
            limits[i].get_obj(), &limit);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         pOut->limits_.push_back(limit);
      }
   }
   
   for (size_t i = 0; i < constraints.size(); i++)
   {
      if (constraints[i].type() != json::ObjectType)
      {
         std::stringstream oss;
         json::write(constraints[i], oss);
         LOG_ERROR_MESSAGE("Unexpected JSON value '" + oss.str() + "' in placement constraints.");
         continue;
      }

      rstudio::spawner::impls::PlacementConstraint constraint;
      Error error = rstudio::spawner::impls::PlacementConstraint::fromJson(
            constraints[i].get_obj(), &constraint);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         pOut->constraints_.push_back(constraint);
      }
   }

   return Success();
}

void LaunchParameters::applyDefaults()
{
   cluster_ = getServerStringOption(kSpawnerDefaultCluster);
   containerImage_ = getServerStringOption(kSpawnerSessionsContainerImage);
}

std::string LaunchParameters::cluster() const
{
   return cluster_;
}

std::string LaunchParameters::containerImage() const
{
   return containerImage_;
}

std::vector<rstudio::spawner::impls::PlacementConstraint> LaunchParameters::constraints() const
{
   return constraints_;
}

std::vector<rstudio::spawner::impls::ResourceLimit> LaunchParameters::limits() const
{
   return limits_;
}

std::string LaunchParameters::name() const
{
   return name_;
}

} // namespace spawner
} // namespace server
} // namespace rstudio


