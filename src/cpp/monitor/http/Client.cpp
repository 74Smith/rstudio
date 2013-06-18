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
#include <core/DateTime.hpp>
#include <core/SafeConvert.hpp>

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

void logErrorHandler(const Error& error)
{
   LOG_ERROR(error);
}

void stderrErrorHandler(const Error& error)
{
   std::cerr << error << std::endl;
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

class MonitorLogWriter : public core::LogWriter
{
public:
   MonitorLogWriter(const std::string& metricsSocket,
                    const std::string& sharedSecret,
                    const std::string& programIdentity)
      : metricsSocket_(metricsSocket),
        sharedSecret_(sharedSecret),
        programIdentity_(programIdentity)
   {
   }

   virtual void log(core::system::LogLevel level, const std::string& message)
   {
      log(programIdentity_, level, message);
   }

   virtual void log(const std::string& programIdentity,
                    core::system::LogLevel level,
                    const std::string& message)
   {
      monitor::http::log(metricsSocket_,
                         sharedSecret_,
                         programIdentity,
                         level,
                         message);
   }

protected:
   std::string metricsSocket_;
   std::string sharedSecret_;
   std::string programIdentity_;
};

class MonitorAsyncLogWriter : public MonitorLogWriter
{
public:
   MonitorAsyncLogWriter(boost::asio::io_service& ioService,
                         const std::string& metricsSocket,
                         const std::string& sharedSecret,
                         const std::string& programIdentity)
      : MonitorLogWriter(metricsSocket, sharedSecret, programIdentity),
        ioService_(ioService)
   {
   }

   virtual void log(core::system::LogLevel level, const std::string& message)
   {
      log(programIdentity_, level, message);
   }

   virtual void log(const std::string& programIdentity,
                    core::system::LogLevel level,
                    const std::string& message)
   {
      monitor::http::logAsync(ioService_,
                              metricsSocket_,
                              sharedSecret_,
                              programIdentity,
                              level,
                              message);
   }

private:
   boost::asio::io_service& ioService_;
};

} // anonymous namespace
   

boost::shared_ptr<core::LogWriter> monitorLogWriter(
                                       const std::string& metricsSocket,
                                       const std::string& sharedSecret,
                                       const std::string& programIdentity)
{
   return boost::shared_ptr<core::LogWriter>(new MonitorLogWriter(
                                                   metricsSocket,
                                                   sharedSecret,
                                                   programIdentity));
}

boost::shared_ptr<core::LogWriter> monitorAsyncLogWriter(
                                       boost::asio::io_service& ioService,
                                       const std::string& metricsSocket,
                                       const std::string& sharedSecret,
                                       const std::string& programIdentity)
{
   return boost::shared_ptr<core::LogWriter>(new MonitorAsyncLogWriter(
                                                   ioService,
                                                   metricsSocket,
                                                   sharedSecret,
                                                   programIdentity));
}

void log(const std::string& metricsSocket,
         const std::string& sharedSecret,
         const std::string& programIdentity,
         core::system::LogLevel level,
         const std::string& message)
{   
   sendMonitorRequestImpl(metricsSocket,
                          sharedSecret,
                          kMonitorLog,
                          logEntryAsJson(programIdentity,
                                         level,
                                         message),
                          stderrErrorHandler);
}

void logAsync(boost::asio::io_service& ioService,
              const std::string& metricsSocket,
              const std::string& sharedSecret,
              const std::string& programIdentity,
              core::system::LogLevel level,
              const std::string& message)
{
   sendMonitorRequestAsyncImpl(ioService,
                               metricsSocket,
                               sharedSecret,
                               kMonitorLog,
                               logEntryAsJson(programIdentity,
                                              level,
                                              message),
                               stderrErrorHandler);
}

void sendMetrics(const std::string& metricsSocket,
                 const std::string& sharedSecret,
                 const std::vector<monitor::metrics::Metric>& metrics)
{
   sendMetricsImpl(metricsSocket, sharedSecret, kMonitorLogMetrics, metrics);
}

void sendMultiMetrics(const std::string& metricsSocket,
                      const std::string& sharedSecret,
                      const std::vector<monitor::metrics::MultiMetric>& metrics)
{
   sendMetricsImpl(metricsSocket,
                   sharedSecret,
                   kMonitorLogMultiMetrics,
                   metrics);
}

void sendMetricsAsync(boost::asio::io_service& ioService,
                      const std::string& metricsSocket,
                      const std::string& sharedSecret,
                      const std::vector<monitor::metrics::Metric>& metrics)
{
   sendMetricsAsyncImpl(ioService,
                        metricsSocket,
                        sharedSecret,
                        kMonitorLogMetrics,
                        metrics);
}


void sendMultiMetricsAsync(
                   boost::asio::io_service& ioService,
                   const std::string& metricsSocket,
                   const std::string& sharedSecret,
                   const std::vector<monitor::metrics::MultiMetric>& metrics)
{
   sendMetricsAsyncImpl(ioService,
                        metricsSocket,
                        sharedSecret,
                        kMonitorLogMultiMetrics,
                        metrics);
}



} // namespace http
} // namespace monitor

