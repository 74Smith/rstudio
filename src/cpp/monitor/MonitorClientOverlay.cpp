/*
 * MonitorClientOverlay.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#ifdef RSTUDIO_SERVER

#include <boost/shared_ptr.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>
#include <core/DateTime.hpp>
#include <core/SafeConvert.hpp>

#include <core/http/Request.hpp>

#include <core/http/LocalStreamBlockingClient.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>

#include <monitor/events/EventUtils.hpp>
#include <monitor/metrics/Metric.hpp>

#include "http/Constants.hpp"

using namespace rstudio::core;

#endif // RSTUDIO_SERVER

namespace rstudio {
namespace monitor {

#ifdef RSTUDIO_SERVER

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

#endif // RSTUDIO_SERVER

void SyncClient::logMessage(const std::string& programIdentity,
                            core::system::LogLevel level,
                            const std::string& message)
{
#ifdef RSTUDIO_SERVER
   sendMonitorRequestImpl(metricsSocket(),
                          sharedSecret(),
                          kMonitorLog,
                          logEntryAsJson(programIdentity,
                                         level,
                                         message),
                          stderrErrorHandler);
#endif // RSTUDIO_SERVER
}

void SyncClient::sendMetrics(const std::vector<metrics::Metric>& metrics)
{
#ifdef RSTUDIO_SERVER
   sendMetricsImpl(metricsSocket(),
                   sharedSecret(),
                   kMonitorLogMetrics,
                   metrics);
#endif // RSTUDIO_SERVER
}

void SyncClient::sendMultiMetrics(
                        const std::vector<metrics::MultiMetric>& metrics)
{
#ifdef RSTUDIO_SERVER
   sendMetricsImpl(metricsSocket(),
                   sharedSecret(),
                   kMonitorLogMultiMetrics,
                   metrics);
#endif // RSTUDIO_SERVER
}

void AsyncClient::logMessage(const std::string& programIdentity,
                             core::system::LogLevel level,
                             const std::string& message)
{
#ifdef RSTUDIO_SERVER
   sendMonitorRequestAsyncImpl(ioService(),
                               metricsSocket(),
                               sharedSecret(),
                               kMonitorLog,
                               logEntryAsJson(programIdentity,
                                              level,
                                              message),
                               stderrErrorHandler);
#endif // RSTUDIO_SERVER
}

void AsyncClient::sendMetrics(const std::vector<metrics::Metric>& metrics)
{
#ifdef RSTUDIO_SERVER
   sendMetricsAsyncImpl(ioService(),
                        metricsSocket(),
                        sharedSecret(),
                        kMonitorLogMetrics,
                        metrics);
#endif // RSTUDIO_SERVER
}

void AsyncClient::sendMultiMetrics(
                              const std::vector<metrics::MultiMetric>& metrics)
{
#ifdef RSTUDIO_SERVER
   sendMetricsAsyncImpl(ioService(),
                        metricsSocket(),
                        sharedSecret(),
                        kMonitorLogMultiMetrics,
                        metrics);
#endif // RSTUDIO_SERVER
}

void SyncClient::logEvent(const Event& event)
{
#ifdef RSTUDIO_SERVER
   sendMonitorRequestImpl(metricsSocket(),
                          sharedSecret(),
                          kMonitorLogEvent,
                          monitor::eventToJson(event));
#endif // RSTUDIO_SERVER
}

void AsyncClient::logEvent(const Event& event)
{
#ifdef RSTUDIO_SERVER
   sendMonitorRequestAsyncImpl(ioService(),
                               metricsSocket(),
                               sharedSecret(),
                               kMonitorLogEvent,
                               monitor::eventToJson(event));
#endif // RSTUDIO_SERVER
}

void SyncClient::logConsoleAction(const audit::ConsoleAction& action)
{
#ifdef RSTUDIO_SERVER
   sendMonitorRequestImpl(metricsSocket(),
                          sharedSecret(),
                          kMonitorLogConsoleAction,
                          monitor::audit::consoleActionToJson(action));
#endif // RSTUDIO_SERVER
}

void AsyncClient::logConsoleAction(const audit::ConsoleAction& action)
{
#ifdef RSTUDIO_SERVER
   sendMonitorRequestAsyncImpl(ioService(),
                               metricsSocket(),
                               sharedSecret(),
                               kMonitorLogConsoleAction,
                               monitor::audit::consoleActionToJson(action));
#endif // RSTUDIO_SERVER
}

} // namespace monitor
} // namespace rstudio


