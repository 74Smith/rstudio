/*
 * DashboardPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/dashboard/DashboardPage.hpp>

#include <iostream>

#include <boost/format.hpp>

#include <core/BoostThread.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>

#include <monitor/metrics/Utilization.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>

#include "admin-config.h"

using namespace core;

namespace admin {
namespace dashboard {

namespace {

const char * const kUnknown = "(Unknown)";

struct SystemUtilizationDisplay
{
   SystemUtilizationDisplay()
      : cpuUsage(kUnknown),
        memoryUsage(kUnknown),
        activeSessions(kUnknown),
        systemLoad(kUnknown),
        swapUsage(kUnknown)
   {
   }

   std::string cpuUsage;
   std::string memoryUsage;
   std::string activeSessions;
   std::string systemLoad;
   std::string swapUsage;
};

SystemUtilizationDisplay getSystemUtilizationDisplay()
{
   // run the scfipt to get the info
   FilePath sysUtilizationPath = admin::options().metricsPath().childPath(
                                                       "rserver-utilization");
   using namespace monitor::metrics;
   SystemUtilization util = getSystemUtilization(sysUtilizationPath);

   // build the display
   SystemUtilizationDisplay display;

   display.cpuUsage = utils::formatPercent(util.cpuPercent) + "%";
   boost::format fmt("%1%%% of %2%");
   display.memoryUsage = boost::str(
              fmt % utils::formatPercent(util.memoryPercent)
                  % utils::formatMB(util.totalMemory));
   display.activeSessions = safe_convert::numberToString(util.activeSessions);
   boost::format loadFmt("%1.1f of %d CPUs");
   display.systemLoad = boost::str(loadFmt % util.loadAverage % util.numCpus);
   display.swapUsage = utils::formatPercent(util.swapPercent) + "%";

   return display;
}

Error renderDashboard(const core::http::Request& request, std::ostream& ostr)
{
   // charts dependencies
   std::map<std::string,std::string> vars;
   vars["charts"] = utils::importChartsHTML();

   // system utilization
   SystemUtilizationDisplay display = getSystemUtilizationDisplay();
   vars["cpu_usage"] = display.cpuUsage;
   vars["memory_usage"] = display.memoryUsage;
   vars["active_sessions"] = display.activeSessions;
   vars["system_load"] = display.systemLoad;
   vars["swap_usage"] = display.swapUsage;

   // cores (required by system load chart)
   vars["cores"] = safe_convert::numberToString(
                                     boost::thread::hardware_concurrency());

   // product info
   vars["rstudio_version"] = RSTUDIO_VERSION;
   vars["license_status"] = "";

   return utils::renderTemplate("dashboard.html", vars, ostr);
}

} // anonymous namespace

Error initializeDashboardPage()
{
   admin::addPageHandler("dashboard", renderDashboard);
   return Success();
}

} // namespace dashboard
} // namespace admin
