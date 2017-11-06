/*
 * Job.cpp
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

#include <boost/foreach.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace spawner {
namespace impls {

using namespace core;

Error ExposedPort::fromJson(const core::json::Object &json, ExposedPort* pOut)
{
   Error error = json::readObject(json,
                                  "targetPort", &pOut->targetPort,
                                  "publishedPort", &pOut->publishedPort);
   if (error)
      return error;

   return Success();
}

Error Mount::fromJson(const json::Object &json, Mount *pOut)
{
   Error error = json::readObject(json,
                                  "source", &pOut->source,
                                  "target", &pOut->target);

   if (error)
      return error;

   error = json::getOptionalParam(json, "readOnly", false, &pOut->readOnly);
   if (error)
      return error;

   return Success();
}

Error JobConfig::fromJson(const json::Object &json, JobConfig *pOut)
{
   Error error = json::readObject(json,
                                  "name", &pOut->name,
                                  "valueType", &pOut->valueType,
                                  "value", &pOut->value);
   if (error)
      return error;

   return Success();
}

Error ResourceLimit::fromJson(const json::Object &json, ResourceLimit *pOut)
{
   Error error = json::readObject(json,
                                  "type", &pOut->type,
                                  "value", &pOut->value);
   if (error)
      return error;

   return Success();
}

Error Job::fromJson(const json::Object &jobJson, Job *pOut)
{
   Error error = json::readObject(jobJson,
                                  "name", &pOut->name,
                                  "user", &pOut->user,
                                  "command", &pOut->command);
   if (error)
      return error;

   // read optional params
   error = json::getOptionalParam(jobJson, "workingDirectory", std::string(), &pOut->workingDirectory);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "containerImage", std::string(), &pOut->containerImage);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "host", std::string(), &pOut->host);
   if (error)
      return error;

   json::Array queuesJson;
   error = json::getOptionalParam(jobJson, "queues", json::Array(), &queuesJson);
   if (error)
      return error;

   BOOST_FOREACH(const json::Value& value, queuesJson)
   {
      if (value.type() != json::StringType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      pOut->queues.push_back(value.get_str());
   }

   json::Array exposedPortsJson;
   error = json::getOptionalParam(jobJson, "exposedPorts", json::Array(), &exposedPortsJson);
   if (error)
      return error;

   BOOST_FOREACH(const json::Value& value, exposedPortsJson)
   {
      if (value.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      ExposedPort port;
      error = ExposedPort::fromJson(value.get_obj(), &port);
      if (error)
         return error;

      pOut->exposedPorts.push_back(port);
   }

   json::Array mountsJson;
   error = json::getOptionalParam(jobJson, "mounts", json::Array(), &mountsJson);
   if (error)
      return error;

   BOOST_FOREACH(const json::Value& value, mountsJson)
   {
      if (value.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      Mount mount;
      error = Mount::fromJson(value.get_obj(), &mount);
      if (error)
         return error;

      pOut->mounts.push_back(mount);
   }

   json::Array configJson;
   error = json::getOptionalParam(jobJson, "config", json::Array(), &configJson);
   if (error)
      return error;

   BOOST_FOREACH(const json::Value& value, configJson)
   {
      if (value.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      JobConfig config;
      error = JobConfig::fromJson(value.get_obj(), &config);
      if (error)
         return error;

      pOut->config.push_back(config);
   }

   json::Array resourceLimitsJson;
   error = json::getOptionalParam(jobJson, "resourceLimits", json::Array(), &resourceLimitsJson);
   if (error)
      return error;

   BOOST_FOREACH(const json::Value& value, resourceLimitsJson)
   {
      if (value.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      ResourceLimit limit;
      error = ResourceLimit::fromJson(value.get_obj(), &limit);
      if (error)
         return error;

      pOut->resourceLimits.push_back(limit);
   }

   return Success();
}

} // namespace impls
} // namespace spawner
} // namespace rstudio
