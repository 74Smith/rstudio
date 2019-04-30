/*
 * ServerJobLauncherParams.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <core/json/RapidJsonRpc.hpp>

#include "ServerJobLauncherParams.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace job_launcher {

LaunchParameters::LaunchParameters()
{
   applyDefaults();
}

LaunchParameters::LaunchParameters(const std::string& cluster,
                                   const std::string& containerImage,
                                   const std::string& name,
                                   const std::vector<rstudio::job_launcher::impls::PlacementConstraint>& constraints,
                                   const std::vector<rstudio::job_launcher::impls::ResourceLimit>& limits,
                                   const std::vector<std::string>& queues) :
   cluster_(cluster),
   containerImage_(containerImage),
   name_(name),
   constraints_(constraints),
   limits_(limits),
   queues_(queues)
{
}

rapid_json::Object LaunchParameters::toJson() const
{
   rapid_json::Object result;
   result["cluster"] = cluster_;
   result["container_image"] = containerImage_;
   result["name"] = name_;

   rapid_json::Array constraintsArray;
   for (const rstudio::job_launcher::impls::PlacementConstraint& constraint : constraints_)
   {
      constraintsArray.push_back(constraint.toJson());
   }
   result["placement_constraints"] = constraintsArray;

   rapid_json::Array limitsArray;
   for (const rstudio::job_launcher::impls::ResourceLimit& limit : limits_)
   {
      limitsArray.push_back(limit.toJson());
   }
   result["resource_limits"] = limitsArray;

   rapid_json::Array queuesArray;
   for (const std::string& queue: queues_)
   {
      queuesArray.push_back(queue);
   }
   result["queues"] = queuesArray;

   return result;
}

Error LaunchParameters::fromJson(const core::rapid_json::Object &params, LaunchParameters *pOut)
{
   // read values
   rapid_json::Array constraints;
   rapid_json::Array limits;
   rapid_json::Array queues;
   Error error = rapid_json::readObject(params,
         "cluster",               &(pOut->cluster_),
         "name",                  &(pOut->name_),
         "resource_limits",       &limits,
         "placement_constraints", &constraints,
         "queues",                &queues);

   if (error)
      return error;

   error = rapid_json::getOptionalParam(params, "container_image", std::string(), &(pOut->containerImage_));
   if (error)
      return error;

   // convert values to types
   for (size_t i = 0; i < limits.size(); ++i)
   {
      // ignore non-objects
      if (limits[i].type() != rapid_json::ObjectType)
      {
         std::stringstream oss;
         rapid_json::write(limits[i], oss);
         LOG_ERROR_MESSAGE("Unexpected JSON value '" + oss.str() + "' in resource limits.");
         continue;
      }

      rstudio::job_launcher::impls::ResourceLimit limit;
      Error error = rstudio::job_launcher::impls::ResourceLimit::fromJson(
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
   
   for (size_t i = 0; i < constraints.size(); ++i)
   {
      if (constraints[i].type() != rapid_json::ObjectType)
      {
         std::stringstream oss;
         rapid_json::write(constraints[i], oss);
         LOG_ERROR_MESSAGE("Unexpected JSON value '" + oss.str() + "' in placement constraints.");
         continue;
      }

      rstudio::job_launcher::impls::PlacementConstraint constraint;
      Error error = rstudio::job_launcher::impls::PlacementConstraint::fromJson(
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

   for (size_t i = 0; i < queues.size(); ++i)
   {
      if (queues[i].type() != rapidjson::kStringType)
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      pOut->queues_.emplace_back(queues[i].get_str());
   }

   return Success();
}

void LaunchParameters::applyDefaults()
{
   cluster_ = getServerStringOption(kLauncherDefaultCluster);
   containerImage_ = getServerStringOption(kLauncherSessionsContainerImage);
}

std::string LaunchParameters::cluster() const
{
   return cluster_;
}

std::string LaunchParameters::containerImage() const
{
   return containerImage_;
}

std::vector<rstudio::job_launcher::impls::PlacementConstraint> LaunchParameters::constraints() const
{
   return constraints_;
}

std::vector<rstudio::job_launcher::impls::ResourceLimit> LaunchParameters::limits() const
{
   return limits_;
}

std::string LaunchParameters::name() const
{
   return name_;
}

std::vector<std::string> LaunchParameters::queues() const
{
   return queues_;
}

} // namespace job_launcher
} // namespace server
} // namespace rstudio


