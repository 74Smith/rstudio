/*
 * ServerJobLauncherParams.cpp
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

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <core/Log.hpp>
#include <core/json/JsonRpc.hpp>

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
                                   const std::vector<std::string>& queues,
                                   const std::string& resourceProfile,
                                   const std::string& awsRoleArn,
                                   const std::string& databricksInstance,
                                   const std::string& snowflakeAccount,
                                   const std::string& snowflakeRole) :
   cluster_(cluster),
   containerImage_(containerImage),
   name_(name),
   constraints_(constraints),
   limits_(limits),
   queues_(queues),
   resourceProfile_(resourceProfile),
   awsRoleArn_(awsRoleArn),
   databricksInstance_(databricksInstance),
   snowflakeAccount_(snowflakeAccount),
   snowflakeRole_(snowflakeRole)
{
}

json::Object LaunchParameters::toJson() const
{
   json::Object result;
   result["cluster"] = cluster_;
   result["container_image"] = containerImage_;
   result["name"] = name_;

   json::Array constraintsArray;
   for (const rstudio::job_launcher::impls::PlacementConstraint& constraint : constraints_)
   {
      constraintsArray.push_back(constraint.toJson());
   }
   result["placement_constraints"] = constraintsArray;

   json::Array limitsArray;
   for (const rstudio::job_launcher::impls::ResourceLimit& limit : limits_)
   {
      limitsArray.push_back(limit.toJson());
   }
   result["resource_limits"] = limitsArray;

   json::Array queuesArray;
   for (const std::string& queue: queues_)
   {
      queuesArray.push_back(json::Value(queue));
   }
   result["queues"] = queuesArray;

   if (!resourceProfile_.empty())
   {
      result["resource_profile"] = resourceProfile_;
   }

   if (!awsRoleArn_.empty())
   {
      result["aws_role"] = awsRoleArn_;
   }

   if (!databricksInstance_.empty())
   {
      result["databricks_instance"] = databricksInstance_;
   }

   if (!snowflakeAccount_.empty())
   {
      result["snowflake_account"] = snowflakeAccount_;
   }

   if (!snowflakeRole_.empty())
   {
      result["snowflake_role"] = snowflakeRole_;
   }

   return result;
}

Error LaunchParameters::fromJson(const core::json::Object &params, LaunchParameters *pOut)
{
   // read values
   json::Array constraints;
   json::Array limits;
   json::Array queues;
   Error error = json::readObject(params,
         "cluster",               (pOut->cluster_),
         "name",                  (pOut->name_));

   if (error)
      return error;

   error = json::getOptionalParam(params, "resource_limits", json::Array(), &limits);
   if (error)
      return error;

   error = json::getOptionalParam(params, "placement_constraints", json::Array(), &constraints);
   if (error)
      return error;

   error = json::getOptionalParam(params, "queues", json::Array(), &queues);
   if (error)
      return error;

   error = json::getOptionalParam(params, "container_image", std::string(), &(pOut->containerImage_));
   if (error)
      return error;

   error = json::getOptionalParam(params, "resource_profile", std::string(),
                                  &(pOut->resourceProfile_));
   if (error)
      return error;

   error = json::getOptionalParam(params, "aws_role", std::string(),
                                  &(pOut->awsRoleArn_));
   if (error)
      return error;

   error = json::getOptionalParam(params, "databricks_instance", std::string(),
                                  &(pOut->databricksInstance_));
   if (error)
      return error;

   error = json::getOptionalParam(params, "snowflake_account", std::string(),
                                  &(pOut->snowflakeAccount_));
   if (error)
      return error;

   error = json::getOptionalParam(params, "snowflake_role", std::string(),
                                  &(pOut->snowflakeRole_));
   if (error)
      return error;

   // convert values to types
   for (size_t i = 0; i < limits.getSize(); ++i)
   {
      // ignore non-objects
      if (!limits[i].isObject())
      {
         std::stringstream oss;
         limits[i].write(oss);
         LOG_ERROR_MESSAGE("Unexpected JSON value '" + oss.str() + "' in resource limits.");
         continue;
      }

      json::Object limitsObj = limits[i].getObject();
      std::string limitValue;
      Error valueError = json::getOptionalParam(limitsObj, "value", std::string(), &limitValue);
      // Skip limits that are missing a value - this means a limit can be set but a value
      // was not provided but the job launcher does not allow a limit with no value.
      if (valueError || limitValue.empty())
         continue;

      rstudio::job_launcher::impls::ResourceLimit limit;
      Error error = rstudio::job_launcher::impls::ResourceLimit::fromJson(
            limits[i].getObject(), &limit);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         pOut->limits_.push_back(limit);
      }
   }
   
   for (size_t i = 0; i < constraints.getSize(); ++i)
   {
      if (!constraints[i].isObject())
      {
         std::stringstream oss;
         constraints[i].write(oss);
         LOG_ERROR_MESSAGE("Unexpected JSON value '" + oss.str() + "' in placement constraints.");
         continue;
      }

      rstudio::job_launcher::impls::PlacementConstraint constraint;
      Error error = rstudio::job_launcher::impls::PlacementConstraint::fromJson(
            constraints[i].getObject(), &constraint);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         pOut->constraints_.push_back(constraint);
      }
   }

   for (size_t i = 0; i < queues.getSize(); ++i)
   {
      if (!queues[i].isString())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      pOut->queues_.emplace_back(queues[i].getString());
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


