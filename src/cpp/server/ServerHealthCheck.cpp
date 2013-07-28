/*
 * ServerHealthCheck.cpp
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

#include "ServerHealthCheck.hpp"

#include <boost/format.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

#include <core/text/TemplateFilter.hpp>

#include <core/system/Process.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <monitor/metrics/Utilization.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>

#include "monitor/MonitorConstants.hpp"

using namespace core;

namespace server {
namespace health_check {

namespace {

std::string formatStat(double value)
{
   boost::format fmt("%1.1f");
   return boost::str(fmt % value);
}

std::string healthCheckTemplate()
{
   // see if we have a health check template, if we do then read and return it
   FilePath templatePath("/etc/rstudio/health-check");
   if (templatePath.exists())
   {
      std::string contents;
      Error error = core::readStringFromFile(templatePath, &contents);
      if (!error)
      {
         return contents;
      }
      else
      {
         LOG_ERROR(error);
      }
   }

   // fallback to default template
   return "active-sessions: #active-sessions#\n"
          "cpu-percent: #cpu-percent#\n"
          "memory-percent: #memory-percent#\n"
          "swap-percent: #swap-percent#\n"
          "load-average: #load-average#";
}

void handleRequest(const http::Request& request, http::Response* pResponse)
{
   // get utilization
   using namespace monitor::metrics;
   FilePath metricsPath = getServerPathOption(kMetricsPath);
   FilePath utilScriptPath = metricsPath.childPath("rserver-utilization");
   SystemUtilization util = getSystemUtilization(utilScriptPath);

   // create vars
   using namespace core::safe_convert;
   std::map<std::string,std::string> vars;
   vars["active-sessions"] = numberToString(util.activeSessions);
   vars["cpu-percent"] = formatStat(util.cpuPercent);
   vars["memory-percent"] = formatStat(util.memoryPercent);
   vars["swap-percent"] = formatStat(util.swapPercent);
   vars["load-average"] = formatStat(util.loadAverage);

   // get the health check template
   std::string healthTemplate = healthCheckTemplate();
   if (boost::algorithm::starts_with(healthTemplate, "<?xml"))
      pResponse->setContentType("text/xml");
   else
      pResponse->setContentType("text/plain");

   // return the status
   pResponse->setNoCacheHeaders();
   pResponse->setBody(healthTemplate, text::TemplateFilter(vars));
}

} // anonymous namespace

Error initialize()
{
   // add the health check if we aren't offline
   if (!server::options().serverOffline())
      uri_handlers::addBlocking("/health-check", handleRequest);

   return Success();
}
   
} // namespace health_check
} // namespace server

