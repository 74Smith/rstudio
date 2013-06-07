/*
 * Client.cpp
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

#include <monitor/http/Client.hpp>

#include <boost/shared_ptr.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>

#include <core/http/Request.hpp>

#include <core/http/LocalStreamBlockingClient.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>

#include <monitor/metrics/Metric.hpp>

#include "Constants.hpp"

using namespace core;

namespace monitor {
namespace http {

namespace {

void responseHandler(const core::http::Response& response)
{
   // do nothing (it's always 200)
}

void errorHandler(const Error& error)
{
   LOG_ERROR(error);
}

template<typename T>
void createLogMetricRequest(const T& metric,
                            const std::string& sharedSecret,
                            core::http::Request* pRequest)
{
   pRequest->setMethod("POST");
   pRequest->setUri(kMonitorLogMetrics);
   pRequest->setHeader("Accept", "*/*");
   pRequest->setHeader("Connection", "close");
   pRequest->setHeader(kMonitorSharedSecretHeader, sharedSecret);

   json::Object metricJson = metrics::metricToJson(metric);
   std::ostringstream ostr;
   json::write(metricJson, ostr);
   pRequest->setBody(ostr.str());
}

template <typename T>
void sendMetricImpl(const std::string& metricsSocket,
                    const std::string& sharedSecret,
                    const T& metric)
{
   core::http::Request request;
   createLogMetricRequest(metric, sharedSecret, &request);
   core::http::Response response;
   Error error = core::http::sendRequest(FilePath(metricsSocket),
                                         request,
                                         &response);
   if (error)
      LOG_ERROR(error);
}

template <typename T>
void sendMetricAsyncImpl(boost::asio::io_service& ioService,
                         const std::string& metricsSocket,
                         const std::string& sharedSecret,
                         const T& metric)
{
   FilePath streamPath(metricsSocket);
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
       new core::http::LocalStreamAsyncClient(ioService, streamPath));

   createLogMetricRequest(metric, sharedSecret, &(pClient->request()));

   pClient->execute(responseHandler, errorHandler);
}

} // anonymous namespace
   

void sendMetrics(const std::string& metricsSocket,
                 const std::string& sharedSecret,
                 const std::vector<metrics::Metric>& metrics)
{
   sendMetricImpl(metricsSocket, sharedSecret, metric);
}

void sendMultiMetrics(const std::string& metricsSocket,
                      const std::string& sharedSecret,
                      const std::vector<metrics::MultiMetric>& metrics)
{
   sendMetricAsyncImpl(ioService,
                       metricsSocket,
                       sharedSecret,
                       metric);
}

void sendMetricsAsync(boost::asio::io_service& ioService,
                      const std::string& metricsSocket,
                      const std::string& sharedSecret,
                      const std::vector<metrics::Metric>& metrics)
{
   sendMetricImpl(metricsSocket, sharedSecret, metric);
}


void sendMultiMetricsAsync(boost::asio::io_service& ioService,
                           const std::string& metricsSocket,
                           const std::string& sharedSecret,
                           const std::vector<metrics::MultiMetric>& metrics)
{
   sendMetricAsyncImpl(ioService,
                       metricsSocket,
                       sharedSecret,
                       metric);
}



} // namespace http
} // namespace monitor

