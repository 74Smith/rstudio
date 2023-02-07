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

#include <prometheus/counter.h>
#include <prometheus/gauge.h>
#include <prometheus/text_serializer.h>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include "server-config.h"

namespace rstudio {
namespace server {
namespace metrics {

namespace {

boost::shared_ptr<prometheus::Registry> s_pRegistry;
boost::shared_ptr<prometheus::Gauge> s_pHttpInFlight;
boost::shared_ptr<prometheus::Family<prometheus::Counter>> s_pHttpResponseSize;
boost::shared_ptr<prometheus::Family<prometheus::Counter>> s_pHttpRequests;
std::vector<boost::shared_ptr<prometheus::Collectable>> s_collectors;

} // anonymous namespace

boost::shared_ptr<prometheus::Registry> registry()
{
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

void httpStart()
{
   s_pHttpInFlight->Increment();
}

void httpEnd(const core::http::Request& request, const core::http::Response& response)
{
   s_pHttpInFlight->Decrement();
   prometheus::Labels labels = {
      {"code", std::to_string(response.statusCode())},
      {"method", request.method()},
   };
   s_pHttpResponseSize->Add(labels).Increment(response.contentLength());
   // TODO: We can't add a full URI because the cardinality would explode, but
   // maybe we can add some form of URI pattern instead -- e.g
   // /s/:sessionId/workspaces/static/:asset. See parseSessionUrl() for the
   // general format of session URLs.
   s_pHttpRequests->Add(labels).Increment();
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
   pResponse->setBody(str);
   pResponse->setStatusCode(200);
}

void initialize()
{
   // Expose a metric with build information.
   prometheus::BuildGauge()
      .Name(prefix() + "build_info")
      .Help("Build information for RStudio Server/Workbench.")
      .Register(*registry())
      .Add({{"version", RSTUDIO_VERSION},
            {"release_name", RSTUDIO_RELEASE_NAME}},
           1.0);

   // Expose metrics for HTTP requests.

   s_pHttpInFlight.reset(&(prometheus::BuildGauge()
      .Name(prefix() + "http_requests_inflight")
      .Help("Number of HTTP requests currently being served.")
      .Register(*registry())
      .Add({})));

   s_pHttpResponseSize.reset(&(prometheus::BuildCounter()
      .Name(prefix() + "http_response_size_bytes_total")
      .Help("Total bytes served in HTTP responses.")
      .Register(*registry())));

   s_pHttpRequests.reset(&(prometheus::BuildCounter()
      .Name(prefix() + "http_requests_total")
      .Help("Total HTTP requests served.")
      .Register(*registry())));
}

} // namespace metrics
} // namespace server
} // namespace rstudio
