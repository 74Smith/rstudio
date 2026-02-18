/*
 * DashboardPage.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <admin/dashboard/DashboardPage.hpp>

#include <iostream>

#include <boost/format.hpp>

#include <core/BoostThread.hpp>
#include <core/http/HeaderCookieConstants.hpp>
#include <core/text/TemplateFilter.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>
#include <shared_core/SafeConvert.hpp>

#include <monitor/metrics/Utilization.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>
#include <admin/Format.hpp>

#include "admin-config.h"

using namespace rstudio::core;

namespace rstudio {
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
   using namespace monitor::metrics;
   SystemUtilization util = getSystemUtilization();

   // build the display
   SystemUtilizationDisplay display;

   display.cpuUsage = utils::formatDecimal(util.cpuPercent, 0);
   display.memoryUsage = utils::formatDecimal(util.memoryPercent, 0);
   display.systemLoad = utils::formatDecimal(util.loadAverage, 1);

   return display;
}

Error renderDashboard(const core::http::Request& request, std::ostream& ostr)
{
   // charts dependencies
   std::map<std::string,std::string> vars;
   vars["charts"] = utils::importChartsHTML();

   using namespace monitor::metrics;
   SystemUtilizationDisplay util = getSystemUtilizationDisplay();
   vars["cpu_usage"] = util.cpuUsage;
   vars["memory_usage"] = util.memoryUsage;
   vars["system_load"] = util.systemLoad;

   // cores (required for load display)
   vars["cores"] = safe_convert::numberToString(
                                     boost::thread::hardware_concurrency());

   FilePath dashboardTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/dashboard.html");
   return core::text::renderTemplate(dashboardTemplate, vars, ostr);
}

Error handleUpdateGages(const core::http::Request& request,
                        core::http::Response* pResponse)
{
   SystemUtilizationDisplay util = getSystemUtilizationDisplay();
   json::Object dataJson;
   dataJson["cpu_usage"] = util.cpuUsage;
   dataJson["memory_usage"] = util.memoryUsage;
   dataJson["system_load"] = util.systemLoad;
   std::stringstream str;
   dataJson.write(str);

   // do not refresh credentials since graphs are updated automatically
   pResponse->addHeader(kRStudioRpcRefreshAuthCreds, "0");

   // set response
   pResponse->setNoCacheHeaders();
   pResponse->setContentType("application/json");
   pResponse->setBody(str);

   return Success();
}

} // anonymous namespace

Error initializeDashboardPage()
{
   admin::addPageHandler("dashboard", renderDashboard);
   admin::addBlockingHandler("update-dashboard-gages", handleUpdateGages);
   return Success();
}

} // namespace dashboard
} // namespace admin
} // namespace rstudio
