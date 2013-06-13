/*
 * Server.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <monitor/http/Server.hpp>

#include <boost/foreach.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/system/PosixUser.hpp>

#include <monitor/metrics/Metric.hpp>

#include "Constants.hpp"

using namespace core;

namespace monitor {
namespace http {

namespace {

bool executeWork(boost::function<void()> work)
{
   work();
   return true;
}

void setResponse(const Error& error, core::http::Response* pResponse)
{
   if (error.code() == json::errc::ParseError ||
       error.code() == json::errc::ParamMissing ||
       error.code() == json::errc::ParamTypeMismatch)
   {
      pResponse->setError(core::http::status::BadRequest,
                          "Missing or invalid JSON parameter");
   }
   else
   {
      pResponse->setError(error);
   }
}

template <typename T>
Error parseMetrics(const std::string& body, T* pMetrics)
{
   // parse the json
   json::Value bodyJson;
   if (!json::parse(body, &bodyJson))
      return Error(json::errc::ParseError, ERROR_LOCATION);


   // check for a single value or an array of values
   if (json::isType<json::Array>(bodyJson))
   {
      json::Array metricsJson = bodyJson.get_array();
      BOOST_FOREACH(const json::Value& metricJson, metricsJson)
      {
         if (!json::isType<json::Object>(metricJson))
            return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

         typename T::value_type metric;
         Error error = metrics::metricFromJson(metricJson.get_obj(), &metric);
         if (error)
            return error;

         pMetrics->push_back(metric);
      }
   }
   else if (json::isType<json::Object>(bodyJson))
   {
      typename T::value_type metric;
      Error error = metrics::metricFromJson(bodyJson.get_obj(), &metric);
      if (error)
         return error;

      pMetrics->push_back(metric);
   }
   else
   {
      return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
   }

   return Success();
}

} // anonymous namespace
   

// add some work to perform periodically
void Server::addPeriodicWork(const boost::function<void()>& work,
                             boost::posix_time::time_duration interval)
{
   boost::shared_ptr<ScheduledCommand>
      pCommand(new PeriodicCommand(interval, boost::bind(executeWork, work)));
   httpServer_.addScheduledCommand(pCommand);
}

// run the server
Error Server::run()
{
   // initialize the local stream
   Error error = httpServer_.init(localStreamPath_);
   if (error)
      return error;

   // add handlers
   httpServer_.addBlockingHandler(kMonitorLogMetrics,
                                  boost::bind(&Server::logMetricsHandler,
                                              this, _1, _2));

   // add handlers
   httpServer_.addBlockingHandler(kMonitorLogMultiMetrics,
                                  boost::bind(&Server::logMultiMetricsHandler,
                                              this, _1, _2));

   // run the server
   error = httpServer_.run();
   if (error)
      return error;

   // wait until stopped
   httpServer_.waitUntilStopped();

   return Success();
}

void Server::logMetricsHandler(const core::http::Request& request,
                              core::http::Response* pResponse)
{
   // verify we have the shared secret
   if (!verifySharedSecret(request))
   {
      pResponse->setStatusCode(core::http::status::Unauthorized);
      return;
   }

   // read metrics
   std::vector<metrics::Metric> metrics;
   Error error = parseMetrics(request.body(), &metrics);
   if (error)
   {
      setResponse(error, pResponse);
      return;
   }

   // pass them off to the metric handler
   std::for_each(metrics.begin(), metrics.end(), metricHandler_);

   // return success
   pResponse->setStatusCode(core::http::status::Ok);
}

void Server::logMultiMetricsHandler(const core::http::Request& request,
                                    core::http::Response* pResponse)
{
   // verify we have the shared secret
   if (!verifySharedSecret(request))
   {
      pResponse->setStatusCode(core::http::status::Unauthorized);
      return;
   }

   // read metrics
   std::vector<metrics::MultiMetric> metrics;
   Error error = parseMetrics(request.body(), &metrics);
   if (error)
   {
      setResponse(error, pResponse);
      return;
   }

   // pass them off to the multi metric handler
   std::for_each(metrics.begin(), metrics.end(), multiMetricHandler_);

   // return success
   pResponse->setStatusCode(core::http::status::Ok);
}

bool Server::verifySharedSecret(const core::http::Request& request)
{
   std::string sharedSecret = request.headerValue(kMonitorSharedSecretHeader);
   return sharedSecret_.empty() || (sharedSecret == sharedSecret_);
}

} // namespace http
} // namespace monitor

