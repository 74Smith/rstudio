/*
 * MonitorClientOverlay.cpp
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

#include <monitor/MonitorClient.hpp>
#include "MonitorClientImpl.hpp"

#include <boost/shared_ptr.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>
#include <core/DateTime.hpp>
#include <core/SafeConvert.hpp>

#include <core/http/Request.hpp>

#include <core/http/LocalStreamBlockingClient.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>

#include <monitor/audit/AuditUtils.hpp>
#include <monitor/events/EventUtils.hpp>
#include <monitor/metrics/Metric.hpp>

#include "http/Constants.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace monitor {

namespace {

void responseHandler(const core::http::Response& response)
{
   // do nothing (it's always 200)
}

void logErrorHandler(const Error& error)
{
   // don't log if this is no such file or directory (occurs commonly
   // during restart/shutdown)
   if (!core::isPathNotFoundError(error) &&
       !core::http::isConnectionUnavailableError(error) &&
       !core::http::isConnectionTerminatedError(error))
   {
      LOG_ERROR(error);
   }
}

void stderrErrorHandler(const Error& error)
{
   std::cerr << core::log::errorAsLogEntry(error) << std::endl;
}

void createMonitorRequest(const std::string& sharedSecret,
                          const std::string& uri,
                          const core::json::Value& bodyJson,
                          core::http::Request* pRequest)
{
   pRequest->setMethod("POST");
   pRequest->setUri(uri);
   pRequest->setHeader("Accept", "*/*");
   pRequest->setHeader("Connection", "close");
   pRequest->setHeader(kMonitorSharedSecretHeader, sharedSecret);

   std::ostringstream ostr;
   json::write(bodyJson, ostr);
   pRequest->setBody(ostr.str());
}

void sendMonitorRequestImpl(const std::string& metricsSocket,
                            const std::string& sharedSecret,
                            const std::string& uri,
                            const core::json::Value& bodyJson,
                            const core::http::ErrorHandler& errorHandler =
                                                              logErrorHandler)
{
   core::http::Request request;
   createMonitorRequest(sharedSecret, uri, bodyJson, &request);
   core::http::Response response;
   Error error = core::http::sendRequest(FilePath(metricsSocket),
                                         request,
                                         &response);
   if (error)
      errorHandler(error);

}

void sendMonitorRequestAsyncImpl(boost::asio::io_service& ioService,
                                 const std::string& metricsSocket,
                                 const std::string& sharedSecret,
                                 const std::string& uri,
                                 const core::json::Value& bodyJson,
                                 const core::http::ErrorHandler& errorHandler =
                                                             logErrorHandler)
{
   FilePath streamPath(metricsSocket);
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
       new core::http::LocalStreamAsyncClient(ioService, streamPath, true));

   createMonitorRequest(sharedSecret, uri, bodyJson, &(pClient->request()));

   pClient->execute(responseHandler, errorHandler);
}

template<typename T>
json::Value createLogMetricsJson(const T& metrics)
{
   json::Array metricsArrayJson;
   for (std::size_t i=0; i<metrics.size(); i++)
   {
      json::Object metricJson = metrics::metricToJson(metrics[i]);
      metricsArrayJson.push_back(metricJson);
   }
   return metricsArrayJson;
}

template <typename T>
void sendMetricsImpl(const std::string& metricsSocket,
                     const std::string& sharedSecret,
                     const std::string& uri,
                     const T& metrics)
{
   sendMonitorRequestImpl(metricsSocket,
                          sharedSecret,
                          uri,
                          createLogMetricsJson(metrics));
}

template <typename T>
void sendMetricsAsyncImpl(boost::asio::io_service& ioService,
                          const std::string& metricsSocket,
                          const std::string& sharedSecret,
                          const std::string& uri,
                          const T& metrics)
{
   sendMonitorRequestAsyncImpl(ioService,
                               metricsSocket,
                               sharedSecret,
                               uri,
                               createLogMetricsJson(metrics));
}

core::json::Object logEntryAsJson(const std::string& programIdentity,
                                  core::system::LogLevel level,
                                  const std::string& message)
{
   core::json::Object fieldsJson;
   fieldsJson[kMonitorLogProgramIdentity] = programIdentity;
   fieldsJson[kMonitorLogLevel] = level;
   fieldsJson[kMonitorLogMessage] = message;
   return fieldsJson;
}

} // anonymous namespace

void SyncClient::logMessage(const std::string& programIdentity,
                            core::system::LogLevel level,
                            const std::string& message)
{
   sendMonitorRequestImpl(metricsSocket(),
                          sharedSecret(),
                          kMonitorLog,
                          logEntryAsJson(programIdentity,
                                         level,
                                         message),
                          stderrErrorHandler);
}

void SyncClient::sendMetrics(const std::vector<metrics::Metric>& metrics)
{
   sendMetricsImpl(metricsSocket(),
                   sharedSecret(),
                   kMonitorLogMetrics,
                   metrics);
}

void SyncClient::sendMultiMetrics(
                        const std::vector<metrics::MultiMetric>& metrics)
{
   sendMetricsImpl(metricsSocket(),
                   sharedSecret(),
                   kMonitorLogMultiMetrics,
                   metrics);
}

void AsyncClient::logMessage(const std::string& programIdentity,
                             core::system::LogLevel level,
                             const std::string& message)
{
   sendMonitorRequestAsyncImpl(ioService(),
                               metricsSocket(),
                               sharedSecret(),
                               kMonitorLog,
                               logEntryAsJson(programIdentity,
                                              level,
                                              message),
                               stderrErrorHandler);
}

void AsyncClient::sendMetrics(const std::vector<metrics::Metric>& metrics)
{
   sendMetricsAsyncImpl(ioService(),
                        metricsSocket(),
                        sharedSecret(),
                        kMonitorLogMetrics,
                        metrics);
}

void AsyncClient::sendMultiMetrics(
                              const std::vector<metrics::MultiMetric>& metrics)
{
   sendMetricsAsyncImpl(ioService(),
                        metricsSocket(),
                        sharedSecret(),
                        kMonitorLogMultiMetrics,
                        metrics);
}

void SyncClient::logEvent(const Event& event)
{
   sendMonitorRequestImpl(metricsSocket(),
                          sharedSecret(),
                          kMonitorLogEvent,
                          monitor::eventToJson(event));
}

void AsyncClient::logEvent(const Event& event)
{
   sendMonitorRequestAsyncImpl(ioService(),
                               metricsSocket(),
                               sharedSecret(),
                               kMonitorLogEvent,
                               monitor::eventToJson(event));
}

void SyncClient::logCommand(const audit::Command& command)
{
   sendMonitorRequestImpl(metricsSocket(),
                          sharedSecret(),
                          kMonitorLogCommand,
                          monitor::audit::commandToJson(command));
}

void AsyncClient::logCommand(const audit::Command& command)
{
   sendMonitorRequestAsyncImpl(ioService(),
                               metricsSocket(),
                               sharedSecret(),
                               kMonitorLogCommand,
                               monitor::audit::commandToJson(command));
}

void SyncClient::logConsoleAction(const audit::ConsoleAction& action)
{
}

void AsyncClient::logConsoleAction(const audit::ConsoleAction& action)
{
}

} // namespace monitor
} // namespace rstudio


