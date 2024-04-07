/*
 * ServerHealthCheck.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include <core/activation/Activation.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/text/TemplateFilter.hpp>

#include <core/system/Process.hpp>
#include <core/system/Xdg.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <monitor/metrics/Utilization.hpp>
#include <monitor/metrics/ProcessInfo.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerScheduler.hpp>

#include "monitor/MonitorConstants.hpp"
#include "ServerJobLauncher.hpp"
#include "ServerActivation.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace health_check {

namespace {

boost::mutex s_mutex;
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
                 "load-average: #load-average#\n"
                 "license-status: #license-status#\n"
                 "license-days-left: #license-days-left#\n"
                 "license-allow-product-usage: #license-allow-product-usage#")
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
   Error error = core::system::xdg::systemConfigDir().getChildren(rstudioConfigFiles);
   if (error)
   {
      LOG_ERROR(error);
      return HealthCheck();
   }

   BOOST_FOREACH(const FilePath& configFile, rstudioConfigFiles)
   {
      std::string filename = configFile.getFilename();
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

void writeResponse(const std::string& healthCheckTemplate,
                   const monitor::metrics::SystemUtilization& util,
                   const boost::optional<json::Array>& launcherSessions,
                   boost::shared_ptr<http::AsyncConnection> ptrConnection,
                   const boost::posix_time::ptime& startTime)
{
   http::Response* pResponse = &ptrConnection->response();

   // system info
   std::map<std::string,std::string> vars;
   std::string cpuPercent, memPercent, swapPercent, loadAvg, numSessionsStr, idleSecondsStr;
   vars["cpu-percent"] = cpuPercent = formatStat(util.cpuPercent);
   vars["memory-percent"] = memPercent = formatStat(util.memoryPercent);
   vars["swap-percent"] = swapPercent = formatStat(util.swapPercent);
   vars["load-average"] = loadAvg = formatStat(util.loadAverage);

   // license info
   vars["license-status"] = core::activation::state();
   vars["license-days-left"] = safe_convert::numberToString(core::activation::daysLeft());
   bool allowProductUsage = server::activation::allowProductUsage();
   vars["license-allow-product-usage"] = allowProductUsage ? "1" : "0";
   if (!allowProductUsage)
   {
      LOG_ERROR_MESSAGE("Health-check returning 500 error due to licensing problem: allowProductUsage = false");
      pResponse->setStatusCode(http::status::InternalServerError);
   }

   // session info
   size_t numSessions = 0;
   if (launcherSessions.has_value())
      numSessions = launcherSessions->getSize();
   else
      numSessions = util.activeSessions;
   vars["active-sessions"] = numSessionsStr = safe_convert::numberToString(numSessions);

   // if no active sessions and idle timer is running, compute number of idle seconds
   std::time_t idleSeconds = 0;
   LOCK_MUTEX(s_mutex)
   {
      if (s_idleTime > 0 && numSessions == 0)
      {
         idleSeconds = std::time(NULL) - s_idleTime;
      }
   }
   END_LOCK_MUTEX
   vars["idle-seconds"] = idleSecondsStr = safe_convert::numberToString(idleSeconds);

   // get the health check template
   if (boost::algorithm::starts_with(healthCheckTemplate, "<?xml"))
      pResponse->setContentType("text/xml");
   else
      pResponse->setContentType("text/plain");

   // return the status
   pResponse->setNoCacheHeaders();
   pResponse->setBody(healthCheckTemplate, text::TemplateFilter(vars));

   ptrConnection->writeResponse();

   boost::posix_time::time_duration requestTime = boost::posix_time::second_clock::universal_time() - startTime;
   LOG_INFO_MESSAGE("Result for /health-check cpu: " + cpuPercent + "% mem: " + memPercent +
                    "% swap: " + swapPercent + "% load: " + loadAvg + " sessions: " + numSessionsStr +
                    " idle: " + idleSecondsStr +
                    "s in: " + std::to_string(requestTime.total_seconds()) +
                    "." + std::to_string(requestTime.total_milliseconds() % 1000) + "s");
}

void handleRequest(const std::string& healthCheckTemplate,
                   boost::shared_ptr<http::AsyncConnection> ptrConnection)
{ 
   using namespace monitor::metrics;

   // Logging this up front in case it does not finish. If a health-check hangs it means a restart so want to be
   // careful to leave a trail in case getSystemUtilization hangs or the server is just overloaded
   LOG_INFO_MESSAGE("Start request: /health-check");

   boost::posix_time::ptime startTime = boost::posix_time::second_clock::universal_time();

   // get utilization
   SystemUtilization util = getSystemUtilization();

   if (job_launcher::launcherSessionsEnabled(false))
   {
      auto onComplete = [=](const json::Array& sessions)
      {
         writeResponse(healthCheckTemplate, util, sessions, ptrConnection, startTime);
      };

      auto onError = [=](const Error& error)
      {
         LOG_ERROR_MESSAGE("Error contacting launcher in health-check - active session count unavailable: " + error.asString());
         writeResponse(healthCheckTemplate, util, boost::none, ptrConnection, startTime);
      };

      job_launcher::getLauncherSessions("*", {"Status"}, {"Pending", "Running"}, onComplete, onError);
   }
   else
   {
      writeResponse(healthCheckTemplate, util, boost::none, ptrConnection, startTime);
   }
}

void updateIdleTime(size_t sessionCount)
{
   LOCK_MUTEX(s_mutex)
   {
      if (sessionCount == 0 && s_idleTime == 0)
      {
         // no sessions, start idle timer
         s_idleTime = std::time(NULL);
      }
      else if (sessionCount > 0)
      {
         // active sessions, reset idle timer
         s_idleTime = 0;
      }
   }
   END_LOCK_MUTEX
   LOG_DEBUG_MESSAGE("Health check finished with: " + std::to_string(sessionCount) + " active sessions");
}

// invoked every 10s; count the number of sessions and record the time at which
// it hits zero
bool pollIdleSessions()
{
   // count the number of active rsession processes
   if (job_launcher::launcherSessionsEnabled(false))
   {
      auto onComplete = [=](const json::Array& sessions)
      {
         updateIdleTime(sessions.getSize());
      };

      auto onError = [=](const Error& error)
      {
         LOG_ERROR(error);
         LOG_ERROR_MESSAGE("Error contacting launcher - cannot update idle time");
         updateIdleTime(0);
      };

      LOG_DEBUG_MESSAGE("Health check start - getting job launcher sessions");
      job_launcher::getLauncherSessions("*", {"Status"}, {"Pending", "Running"}, onComplete, onError);
   }
   else
   {
      LOG_DEBUG_MESSAGE("Health check start - getting local sessions");
      updateIdleTime(monitor::metrics::getActiveSessions().size());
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
      uri_handlers::add(
               healthCheck.path,
               boost::bind(handleRequest, healthCheck.contents, _1));

      // periodically update idle time
      scheduler::addCommand(
         boost::shared_ptr<ScheduledCommand>(new PeriodicCommand(
            boost::posix_time::seconds(10), pollIdleSessions, false)));
      LOG_INFO_MESSAGE("Health check enabled at /health-check");
   }
   else
      LOG_INFO_MESSAGE("Health check endpoint not enabled - set " kServerHealthCheckEnabled "=1 in rserver.conf");

   return Success();
}
   
} // namespace health_check
} // namespace server
} // namespace rstudio

