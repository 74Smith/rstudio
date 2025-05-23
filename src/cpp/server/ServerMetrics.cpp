/*
 * ServerMetrics.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include "ServerMetrics.hpp"
#include "ServerMetricsOverlay.hpp"

#include <prometheus/counter.h>
#include <prometheus/gauge.h>
#include <prometheus/histogram.h>
#include <prometheus/text_serializer.h>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/AsyncServer.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/Log.hpp>

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/ServerUriHandlers.hpp>

#include "server-config.h"

namespace rstudio {
namespace server {
namespace metrics {

namespace {

// At some point this class could move to core/http/metrics package so it can be used by job launcher or other http servers
class PrometheusStatsProvider : public core::http::AsyncServerStatsProvider
{
public:
   PrometheusStatsProvider(const std::string& prefix, boost::shared_ptr<prometheus::Registry> registry)
   {
      pHttpInFlight_ = &(prometheus::BuildGauge()
         .Name(prefix + "http_requests_inflight")
         .Help("Number of HTTP requests currently being served.")
         .Register(*registry)
         .Add({}));

      pHttpHandlersInFlight_ = &(prometheus::BuildGauge()
         .Name(prefix + "http_handlers_inflight")
         .Help("Number of http handlers occupying worker threads")
         .Register(*registry)
         .Add({}));

      pHttpResponseSize_ = &(prometheus::BuildCounter()
         .Name(prefix + "http_response_size_bytes_total")
         .Help("Total bytes served in HTTP responses.")
         .Register(*registry));

      pHttpRequests_ = &(prometheus::BuildCounter()
         .Name(prefix + "http_requests_total")
         .Help("Total HTTP requests served.")
         .Register(*registry));

      pHttpResponseTime_ = &(prometheus::BuildHistogram()
         .Name(prefix + "http_response_duration_seconds")
         .Help("Duration of HTTP requests served, in seconds.")
         .Register(*registry));
   }

   virtual ~PrometheusStatsProvider()
   {
   }

   virtual void httpStart(const core::http::AsyncConnection& connection)
   {
      pHttpInFlight_->Increment();
      pHttpHandlersInFlight_->Increment();
   }

   // Called when the http handler itself is finished. Since handlers are the biggest consumer of CPU time
   // on the thread-pool, this is a rough estimate of the number of threads used in the thread pool
   virtual void httpEndHandler(const core::http::AsyncConnection& connection)
   {
      pHttpHandlersInFlight_->Decrement();

      const core::http::Request& request = connection.request();
      boost::posix_time::ptime startTime = request.startTime();
      if (!startTime.is_not_a_date_time())
      {
         boost::posix_time::time_duration handlerDuration = boost::posix_time::microsec_clock::universal_time() - startTime;
         if (handlerDuration.total_milliseconds() > 100)
            LOG_DEBUG_MESSAGE("Slow request handler for: " + request.debugInfo() + " spent: " + std::to_string(handlerDuration.total_milliseconds()) + "ms on thread");
      }
   }

   // Some job_status connections are just passively closed in the constructor and there's no access to 
   // the request/response info at that time so just make sure to decrement the inflight counter.
   virtual void httpNoResponse()
   {
      pHttpInFlight_->Decrement();
   }

   virtual void httpEnd(const core::http::Request& request, const core::http::Response& response, const bool isStreaming)
   {
      pHttpInFlight_->Decrement();
      prometheus::Labels labels = {
         {"code", std::to_string(response.statusCode())},
         {"method", request.method()},
         {"uri", request.handlerPrefix()}
      };
      pHttpResponseSize_->Add(labels).Increment(response.contentLength());
      pHttpRequests_->Add(labels).Increment();

      if (!isStreaming)
      {
         boost::posix_time::ptime startTime = request.startTime();
         if (!startTime.is_not_a_date_time())
         {
            boost::posix_time::time_duration requestDuration = boost::posix_time::microsec_clock::universal_time() - startTime;
            pHttpResponseTime_->Add(labels,
                 prometheus::Histogram::BucketBoundaries{0, 0.1, 0.3, 0.5, 1, 5, 10, 30, 60, 300})
                 .Observe(((double) requestDuration.total_milliseconds()) / 1000.0);
         }
      }
   }

   int getInFlightCount()
   {
      return (int) pHttpInFlight_->Value();
   }

   prometheus::Gauge* pHttpInFlight_;
   prometheus::Gauge* pHttpHandlersInFlight_;
   prometheus::Family<prometheus::Histogram>* pHttpResponseTime_;
   prometheus::Family<prometheus::Counter>* pHttpResponseSize_;
   prometheus::Family<prometheus::Counter>* pHttpRequests_;
};


boost::shared_ptr<prometheus::Registry> s_pRegistry;
std::vector<boost::shared_ptr<prometheus::Collectable>> s_collectors;

boost::shared_ptr<PrometheusStatsProvider> s_pHttpStatsProvider;

prometheus::Family<prometheus::Counter>* s_pSessionsLaunched;
prometheus::Family<prometheus::Counter>* s_pSessionsFailed;
prometheus::Family<prometheus::Histogram>* s_pSessionStartTime;
prometheus::Family<prometheus::Histogram>* s_pSessionStartConnectTime;
prometheus::Family<prometheus::Histogram>* s_pSessionDuration;
prometheus::Gauge* s_pActiveUserSessions;
prometheus::Family<prometheus::Counter>* s_pJobsLaunched;

} // anonymous namespace

boost::shared_ptr<prometheus::Registry> registry()
{
   // Lazily create the registry and other prometheus objects rather than static to avoid
   // the destructor during the daemonize process when rserver forks
   if (!s_pRegistry)
   {
      s_pRegistry.reset(new prometheus::Registry());
   }

   return s_pRegistry;
}

void registerCollector(boost::shared_ptr<prometheus::Collectable> collector)
{
   s_collectors.push_back(std::move(collector));
}

std::string prefix()
{
   return std::string(RSTUDIO_VERSION_SUFFIX).find("pro") != std::string::npos ?
      "pwb_" : "rserver_";
}

std::string editorFromSessionContextEditor(const std::string& sessionEditor)
{
   if (sessionEditor == kWorkbenchRStudio)
   {
      return kEditorRStudio;
   }
   else if (sessionEditor == kWorkbenchVSCode)
   {
      return kEditorVSCode;
   }
   else if (sessionEditor == kWorkbenchJupyterLab ||
            sessionEditor == kWorkbenchJupyterNotebook)
   {
      return kEditorJupyter;
   }
   return sessionEditor;
}

void sessionLaunch(const std::string& sessionEditor, const std::string & guid)
{
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Monitoring, false))
      return;

   if (sessionEditor.empty())
      return;

   prometheus::Labels labels = {
      {"type", sessionEditor},
      {"user_guid", guid}
   };
   s_pSessionsLaunched->Add(labels).Increment();
}

void sessionStart(const std::string& sessionEditor, const std::string& username, boost::posix_time::time_duration startDuration)
{
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Monitoring, false))
      return;

   if (sessionEditor.empty())
   {
      LOG_DEBUG_MESSAGE("Ignoring session start with no editor");
      return;
   }
   prometheus::Labels labels = {
      {"type", sessionEditor}
   };
   s_pSessionStartTime->Add(labels,
        prometheus::Histogram::BucketBoundaries{0, 1, 5, 10, 30, 60, 300})
        .Observe(((double) startDuration.total_milliseconds()) / 1000.0);
}

void sessionStartConnect(const std::string& sessionEditor, const std::string& username, boost::posix_time::time_duration startDuration)
{
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Monitoring, false))
      return;

   if (sessionEditor.empty())
   {
      LOG_DEBUG_MESSAGE("Ignoring session start connection with no editor");
      return;
   }
   prometheus::Labels labels = {
      {"type", sessionEditor}
   };
   s_pSessionStartConnectTime->Add(labels,
        prometheus::Histogram::BucketBoundaries{0, 1, 5, 10, 30, 60, 300})
        .Observe(((double) startDuration.total_milliseconds()) / 1000.0);
}

void sessionExit(const std::string& editor, const std::string& state,
                 boost::posix_time::time_duration duration)
{
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Monitoring, false))
      return;

   // Buckets for my best-guess at realistic session times: 5m, 30m, 1h, 3h, 6h,
   // 24h, 72h, 10d.
   static prometheus::Histogram::BucketBoundaries buckets =
      {0, 300, 1800, 3600, 10800, 21600, 86400, 259200, 864000};

   if (editor.empty() || !core::r_util::ActiveSession::isExitedState(state))
   {
      return;
   }

   prometheus::Labels labels = {{"type", editor}};
   if (state != core::r_util::kActivityStateFinished &&
       state != core::r_util::kActivityStateSuspended)
   {
      s_pSessionsFailed->Add(labels).Increment();
   }
   if (!duration.is_not_a_date_time() && !duration.is_negative())
   {
      s_pSessionDuration->Add(labels, buckets)
         .Observe((double) duration.total_seconds());
   }
}

void setActiveUserSessionCount(int count)
{
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Monitoring, false))
      return;

   if (s_pActiveUserSessions)
      s_pActiveUserSessions->Set((double) count);
}

void workbenchJobLaunch(const std::string& jobType, const bool isAudited)
{
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Monitoring, false))
      return;

   if (jobType.empty())
      return;

   prometheus::Labels labels = {
      {"type", jobType},
      {"audited", isAudited ? "true" : "false"}
   };
   s_pJobsLaunched->Add(labels).Increment();
}

boost::shared_ptr<core::http::AsyncServerStatsProvider> statsProvider()
{
   if (!s_pHttpStatsProvider)
   {
     s_pHttpStatsProvider.reset(new PrometheusStatsProvider(prefix(), registry()));
   }
   return s_pHttpStatsProvider;
}

void handle(const core::http::Request& request, core::http::Response* pResponse)
{
   prometheus::TextSerializer ser;
   pResponse->setContentType("text/plain;version=0.0.4");
   std::stringstream str;
   ser.Serialize(str, s_pRegistry->Collect());
   for (const auto& c : s_collectors)
   {
      ser.Serialize(str, c->Collect());
   }

   overlay::appendOverlayData(str);

   pResponse->setBody(str);
   pResponse->setStatusCode(200);

   LOG_DEBUG_MESSAGE("Handled metrics request: " + request.debugInfoFinal());
}

core::Error initialize()
{
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Monitoring, false))
      return core::Success();

   // Expose a metric with build information.
   prometheus::BuildGauge()
      .Name(prefix() + "build_info")
      .Help("Build information for RStudio Server/Workbench.")
      .Register(*registry())
      .Add({{"version", RSTUDIO_VERSION},
            {"release_name", RSTUDIO_RELEASE_NAME}},
           1.0);

   s_pSessionsLaunched = &(prometheus::BuildCounter()
         .Name(prefix() + "sessions_launched_total")
         .Help("Cumulative IDE sessions launched from this server.")
         .Register(*registry()));

   s_pSessionsFailed = &(prometheus::BuildCounter()
         .Name(prefix() + "sessions_failed_total")
         .Help("IDE sessions known to have exited abnormally.")
         .Register(*registry()));

   s_pSessionStartTime = &(prometheus::BuildHistogram()
         .Name(prefix() + "session_startup_duration_seconds")
         .Help("Duration in seconds for session starts recorded by this server as sessions go from 'starting' to 'active' (misses some fast session starts).")
         .Register(*registry()));

   s_pSessionStartConnectTime = &(prometheus::BuildHistogram()
         .Name(prefix() + "session_startup_and_connect_duration_seconds")
         .Help("Duration in seconds for sessions both started and joined by this server (misses unjoined sessions and inaccurate when load balancing).")
         .Register(*registry()));

   s_pSessionDuration = &(prometheus::BuildHistogram()
         .Name(prefix() + "session_duration_seconds")
         .Help("Total session duration, in seconds. Includes sessions that exited abnormally.")
         .Register(*registry()));

   s_pActiveUserSessions = &(prometheus::BuildGauge()
      .Name(prefix() + "active_user_sessions")
      .Help("Number of active user login sessions from this server.")
      .Register(*registry())
      .Add({}));

   s_pJobsLaunched = &(prometheus::BuildCounter()
         .Name(prefix() + "jobs_launched_total")
         .Help("Cumulative Workbench jobs launched from this server.")
         .Register(*registry()));

   uri_handlers::addBlocking("/metrics", metrics::handle);

   return overlay::initialize();
}

} // namespace metrics
} // namespace server
} // namespace rstudio
