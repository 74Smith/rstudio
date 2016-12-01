/*
 * ServerHealthCheck.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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
#include <boost/foreach.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/text/TemplateFilter.hpp>

#include <core/system/Process.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <monitor/metrics/Utilization.hpp>
#include <monitor/metrics/ProcessInfo.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerScheduler.hpp>

#include "monitor/MonitorConstants.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace health_check {

namespace {

std::time_t s_idleTime = 0;

std::string formatStat(double value)
{
   boost::format fmt("%1.1f");
   return boost::str(fmt % value);
}

struct HealthCheck
{
   HealthCheck()
      : path("/health-check"),
        contents("active-sessions: #active-sessions#\n"
                 "idle-seconds: #idle-seconds#\n"
                 "cpu-percent: #cpu-percent#\n"
                 "memory-percent: #memory-percent#\n"
                 "swap-percent: #swap-percent#\n"
                 "load-average: #load-average#")
   {
   }

   HealthCheck(const std::string& path, const std::string& contents)
      : path(path), contents(contents)
   {
   }
   std::string path;
   std::string contents;
};

HealthCheck readHealthCheck()
{
   // see if we have a health check template, if we do then read and return it
   std::vector<FilePath> rstudioConfigFiles;
   Error error = FilePath("/etc/rstudio").children(&rstudioConfigFiles);
   if (error)
   {
      LOG_ERROR(error);
      return HealthCheck();
   }

   BOOST_FOREACH(const FilePath& configFile, rstudioConfigFiles)
   {
      std::string filename = configFile.filename();
      if (boost::algorithm::starts_with(filename, "health-check"))
      {
         std::string contents;
         Error error = core::readStringFromFile(configFile, &contents);
         if (!error)
         {
            return HealthCheck("/" + filename, contents);
         }
         else
         {
            LOG_ERROR(error);
            return HealthCheck();
         }
      }
   }

   // none found, return default
   return HealthCheck();
}

void handleRequest(const std::string& healthCheckTemplate,
                   const http::Request&,
                   http::Response* pResponse)
{ 
   // get utilization
   using namespace monitor::metrics;
   SystemUtilization util = getSystemUtilization();

   // if no active sessions and idle timer is running, compute number of
   // idle seconds
   std::time_t idleSeconds = 0;
   if (s_idleTime > 0 && util.activeSessions == 0) {
      idleSeconds = std::time(NULL) - s_idleTime;
   }

   // create vars
   using namespace core::safe_convert;
   std::map<std::string,std::string> vars;
   vars["active-sessions"] = numberToString(util.activeSessions);
   vars["idle-seconds"] = numberToString(idleSeconds);
   vars["cpu-percent"] = formatStat(util.cpuPercent);
   vars["memory-percent"] = formatStat(util.memoryPercent);
   vars["swap-percent"] = formatStat(util.swapPercent);
   vars["load-average"] = formatStat(util.loadAverage);

   // get the health check template
   if (boost::algorithm::starts_with(healthCheckTemplate, "<?xml"))
      pResponse->setContentType("text/xml");
   else
      pResponse->setContentType("text/plain");

   // return the status
   pResponse->setNoCacheHeaders();
   pResponse->setBody(healthCheckTemplate, text::TemplateFilter(vars));
}

// invoked every 10s; count the number of sessions and record the time at which
// it hits zero
bool pollIdleSessions()
{
   // count the number of active rsession processes -- this is relatively 
   // inexpensive as it only reads /proc
   int sessions = monitor::metrics::getProcesses("rsession").size();
   if (sessions == 0 && s_idleTime == 0) {
      // no sessions, start idle timer
      s_idleTime = std::time(NULL);
   } else if (sessions > 0) {
      // active sessions, reset idle timer
      s_idleTime = 0;
   }

   return true;
}

} // anonymous namespace

Error initialize()
{
   // add the health check if we aren't offline
   if (!server::options().serverOffline() &&
       server::getServerBoolOption(kServerHealthCheckEnabled))
   {
      HealthCheck healthCheck = readHealthCheck();
      uri_handlers::addBlocking(
               healthCheck.path,
               boost::bind(handleRequest, healthCheck.contents, _1, _2));

      // periodically update idle time
      scheduler::addCommand(
         boost::shared_ptr<ScheduledCommand>(new PeriodicCommand(
            boost::posix_time::seconds(10), pollIdleSessions, false)));
   }

   return Success();
}
   
} // namespace health_check
} // namespace server
} // namespace rstudio

