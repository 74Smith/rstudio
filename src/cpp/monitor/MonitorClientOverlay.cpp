/*
 * MonitorClientOverlay.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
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
#include <shared_core/Error.hpp>
#include <core/DateTime.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/SocketRpc.hpp>

#include <core/http/Request.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>

#include <core/http/LocalStreamBlockingClient.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpBlockingClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>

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
      Error logError(error);
      logError.addProperty("description", 
            "Failed request to auditing and monitoring service rserver-monitor");
      LOG_ERROR(logError);
   }
}

void stderrErrorHandler(const Error& error)
{
   std::cerr << core::log::errorAsLogEntry(error) << std::endl;
}

void createMonitorRequest(const std::string& auth,
                          bool useSharedSecret,
                          socket_rpc::RpcAuthCallback authCallback,
                          const std::string& uri,
                          const core::json::Value& bodyJson,
                          core::http::Request* pRequest)
{
   pRequest->setMethod("POST");
   pRequest->setUri(uri);
   pRequest->setHeader("Accept", "*/*");
   pRequest->setHeader("Connection", "close");

   if (authCallback)
      authCallback(pRequest);
   else if (useSharedSecret)
      pRequest->setHeader(kMonitorSharedSecretHeader, auth);
   else
      pRequest->setHeader(kRStudioRpcCookieHeader, auth);

   pRequest->setBody(bodyJson.write());
}

void createMonitorRequest(const std::string& tcpAddress,
                          const std::string& auth,
                          bool useSharedSecret,
                          socket_rpc::RpcAuthCallback authCallback,
                          const std::string& uri,
                          const core::json::Value& bodyJson,
                          core::http::Request* pRequest)
{
   // add additional Host header (needed for TCP connections)
   pRequest->setHost(tcpAddress);

   createMonitorRequest(auth, useSharedSecret, authCallback, uri, bodyJson, pRequest);
}

void sendMonitorRequestImpl(const std::string& metricsSocket,
                            const std::string& auth,
                            bool useSharedSecret,
                            socket_rpc::RpcAuthCallback authCallback,
                            const std::string& uri,
                            const core::json::Value& bodyJson,
                            const core::http::ErrorHandler& errorHandler =
                                                              logErrorHandler)
{
   core::http::Request request;
   createMonitorRequest(auth, useSharedSecret, authCallback, uri, bodyJson, &request);
   core::http::Response response;
   Error error = core::http::sendRequest(FilePath(metricsSocket),
                                         request,
                                         &response);
   if (error)
   {
      error.addProperty("socket", metricsSocket);
      error.addProperty("uri", uri);
      errorHandler(error);
   }

}

void sendMonitorRequestImpl(const std::string& tcpAddress,
                            const std::string& tcpPort,
                            bool useSsl,
                            bool verifySslCerts,
                            std::string auth,
                            bool useSharedSecret,
                            socket_rpc::RpcAuthCallback authCallback,
                            const std::string& uri,
                            const core::json::Value& bodyJson,
                            const core::http::ErrorHandler& errorHandler =
                                                              logErrorHandler)
{
   core::http::Request request;
   createMonitorRequest(tcpAddress, auth, useSharedSecret, authCallback, uri, bodyJson, &request);
   core::http::Response response;

   Error error;

   if (useSsl)
   {
      error = core::http::sendSslRequest(tcpAddress,
                                         tcpPort,
                                         verifySslCerts,
                                         request,
                                         &response);
   }
   else
   {
      error = core::http::sendRequest(tcpAddress,
                                      tcpPort,
                                      request,
                                      &response);
   }

   if (error)
   {
      error.addProperty("address", tcpAddress + ":" + tcpPort);
      error.addProperty("uri", uri);
      errorHandler(error);
   }

}

void sendMonitorRequestImpl(const SyncClient& client,
                            const std::string& uri,
                            const core::json::Value& bodyJson,
                            const core::http::ErrorHandler& errorHandler = logErrorHandler)
{
   if (client.tcpAddress().empty())
   {
      sendMonitorRequestImpl(client.metricsSocket(),
                             client.auth(),
                             client.useSharedSecret(),
                             client.authCallback(),
                             uri,
                             bodyJson,
                             errorHandler);
   }
   else
   {
      sendMonitorRequestImpl(client.tcpAddress(),
                             client.tcpPort(),
                             client.useSsl(),
                             client.verifySslCerts(),
                             client.auth(),
                             client.useSharedSecret(),
                             client.authCallback(),
                             client.prefixUri() + uri,
                             bodyJson,
                             errorHandler);
   }
}

void sendMonitorRequestAsyncImpl(boost::asio::io_context& ioContext,
                                 const std::string& metricsSocket,
                                 const std::string& auth,
                                 bool useSharedSecret,
                                 socket_rpc::RpcAuthCallback authCallback,
                                 const std::string& uri,
                                 const core::json::Value& bodyJson,
                                 const core::http::ErrorHandler& errorHandler =
                                                             logErrorHandler)
{
   FilePath streamPath(metricsSocket);
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
       new core::http::LocalStreamAsyncClient(ioContext, streamPath, true));

   createMonitorRequest(auth, useSharedSecret, authCallback, uri, bodyJson, &(pClient->request()));

   pClient->execute(responseHandler, errorHandler);
}

void sendMonitorRequestAsyncImpl(boost::asio::io_context& ioContext,
                                 const std::string& tcpAddress,
                                 const std::string& tcpPort,
                                 bool useSsl,
                                 bool verifySslCerts,
                                 const std::string& auth,
                                 bool useSharedSecret,
                                 socket_rpc::RpcAuthCallback authCallback,
                                 const std::string& uri,
                                 const core::json::Value& bodyJson,
                                 const core::http::ErrorHandler& errorHandler =
                                                             logErrorHandler)
{
   boost::shared_ptr<core::http::IAsyncClient> pClient;
   if (useSsl)
       pClient.reset(new core::http::TcpIpAsyncClientSsl(ioContext, tcpAddress, tcpPort, verifySslCerts));
   else
      pClient.reset(new core::http::TcpIpAsyncClient(ioContext, tcpAddress, tcpPort));

   createMonitorRequest(tcpAddress, auth, useSharedSecret, authCallback, uri, bodyJson, &(pClient->request()));

   pClient->execute(responseHandler, errorHandler);
}

void sendMonitorRequestAsyncImpl(const AsyncClient& client,
                                 const std::string& uri,
                                 const core::json::Value& bodyJson,
                                 const core::http::ErrorHandler& errorHandler = logErrorHandler)
{
   if (client.tcpAddress().empty())
   {
      sendMonitorRequestAsyncImpl(client.ioContext(),
                                  client.metricsSocket(),
                                  client.auth(),
                                  client.useSharedSecret(),
                                  client.authCallback(),
                                  uri,
                                  bodyJson,
                                  errorHandler);
   }
   else
   {
      sendMonitorRequestAsyncImpl(client.ioContext(),
                                  client.tcpAddress(),
                                  client.tcpPort(),
                                  client.useSsl(),
                                  client.verifySslCerts(),
                                  client.auth(),
                                  client.useSharedSecret(),
                                  client.authCallback(),
                                  client.prefixUri() + uri,
                                  bodyJson,
                                  errorHandler);
   }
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
void sendMetricsImpl(const SyncClient& client,
                     const std::string& uri,
                     const T& metrics)
{
   if (client.tcpAddress().empty())
   {
      sendMonitorRequestImpl(client.metricsSocket(),
                             client.auth(),
                             client.useSharedSecret(),
                             client.authCallback(),
                             uri,
                             createLogMetricsJson(metrics));
   }
   else
   {
      sendMonitorRequestImpl(client.tcpAddress(),
                             client.tcpPort(),
                             client.useSsl(),
                             client.verifySslCerts(),
                             client.auth(),
                             client.useSharedSecret(),
                             client.authCallback(),
                             client.prefixUri() + uri,
                             createLogMetricsJson(metrics));
   }
}

template <typename T>
void sendMetricsAsyncImpl(const AsyncClient& client,
                          const std::string& uri,
                          const T& metrics)
{
   if (client.tcpAddress().empty())
   {
      sendMonitorRequestAsyncImpl(client.ioContext(),
                                  client.metricsSocket(),
                                  client.auth(),
                                  client.useSharedSecret(),
                                  client.authCallback(),
                                  uri,
                                  createLogMetricsJson(metrics));
   }
   else
   {
      sendMonitorRequestAsyncImpl(client.ioContext(),
                                  client.tcpAddress(),
                                  client.tcpPort(),
                                  client.useSsl(),
                                  client.verifySslCerts(),
                                  client.auth(),
                                  client.useSharedSecret(),
                                  client.authCallback(),
                                  client.prefixUri() + uri,
                                  createLogMetricsJson(metrics));
   }
}

core::json::Object logEntryAsJson(const std::string& programIdentity,
                                  core::log::LogLevel level,
                                  const std::string& message)
{
   core::json::Object fieldsJson;
   fieldsJson[kMonitorLogProgramIdentity] = programIdentity;
   fieldsJson[kMonitorLogLevel] = static_cast<int>(level);
   fieldsJson[kMonitorLogMessage] = message;
   return fieldsJson;
}

} // anonymous namespace

void SyncClient::logMessage(const std::string& programIdentity,
                            core::log::LogLevel level,
                            const std::string& message)
{
   sendMonitorRequestImpl(*this,
                          kMonitorLog,
                          logEntryAsJson(programIdentity,
                                         level,
                                         message),
                          stderrErrorHandler);
}

void SyncClient::sendMetrics(const std::vector<metrics::Metric>& metrics)
{
   sendMetricsImpl(*this,
                   kMonitorLogMetrics,
                   metrics);
}

void SyncClient::sendMultiMetrics(
                        const std::vector<metrics::MultiMetric>& metrics)
{
   sendMetricsImpl(*this,
                   kMonitorLogMultiMetrics,
                   metrics);
}

void AsyncClient::logMessage(const std::string& programIdentity,
                             core::log::LogLevel level,
                             const std::string& message)
{
   sendMonitorRequestAsyncImpl(*this,
                               kMonitorLog,
                               logEntryAsJson(programIdentity,
                                              level,
                                              message),
                               stderrErrorHandler);
}

void AsyncClient::sendMetrics(const std::vector<metrics::Metric>& metrics)
{
   sendMetricsAsyncImpl(*this,
                        kMonitorLogMetrics,
                        metrics);
}

void AsyncClient::sendMultiMetrics(
                              const std::vector<metrics::MultiMetric>& metrics)
{
   sendMetricsAsyncImpl(*this,
                        kMonitorLogMultiMetrics,
                        metrics);
}

void SyncClient::logEvent(const Event& event)
{
   sendMonitorRequestImpl(*this,
                          kMonitorLogEvent,
                          monitor::eventToJson(event));
}

void AsyncClient::logEvent(const Event& event)
{
   sendMonitorRequestAsyncImpl(*this,
                               kMonitorLogEvent,
                               monitor::eventToJson(event));
}

void SyncClient::logConsoleAction(const audit::ConsoleAction& action)
{
   sendMonitorRequestImpl(*this,
                          kMonitorLogConsoleAction,
                          monitor::audit::consoleActionToJson(action));
}

void AsyncClient::logConsoleAction(const audit::ConsoleAction& action)
{
   sendMonitorRequestAsyncImpl(*this,
                               kMonitorLogConsoleAction,
                               monitor::audit::consoleActionToJson(action));

}

} // namespace monitor
} // namespace rstudio


