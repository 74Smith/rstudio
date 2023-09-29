/*
 * LogsPage.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <core/text/TemplateFilter.hpp>

#include <admin/logs/LogsPage.hpp>
#include <admin/AdminOptions.hpp>

#include <map>

#include <admin/AdminUtils.hpp>
#include <admin/AdminRouter.hpp>

#include <admin/logs/Logs.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace admin {
namespace logs {

namespace  {

std::string s_logFileNames[] = {"monitor", "rserver", "rserver-launcher", "rserver-http-access", "rserver-acls", "rserver-pam",
                                "rserver-saml", "rserver-openid", "rserver-admin", "rserver-session-reaper"};

}

void initLogFileVars(std::map<std::string,std::string>& vars, const std::string& logFileName)
{
   vars["logFileName"] = logFileName;
  // Compute #logFileName_atts# for each log file based on if it's current and exists - used in templates/logs.html
   for (const std::string& logFile : s_logFileNames)
   {
      std::string atts;
      if (logFile == logFileName || (logFile == "monitor" && logFileName.empty()))
         atts = "selected ";
      if (!getLogFilePath(logFile).exists())
         atts += "disabled";
      vars[ logFile + "_atts" ] = atts;
   }
}

namespace  {

Error renderLogs(const core::http::Request& request, std::ostream& ostr)
{
   // render template
   std::map<std::string,std::string> vars;
   std::string logFileName = request.queryParamValue(kLogFileNameQueryParam);
   std::string username = request.queryParamValue(kUserQueryParam);
   vars["datatable"] = LogsDataTable(username, true, logFileName).tableHTML();

   initLogFileVars(vars, logFileName);

   FilePath logsTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/logs.html");
   return core::text::renderTemplate(logsTemplate, vars, ostr);
}

} // anonymous namespace

Error initializeLogsPage()
{  
   // page handler for logs admin page
   admin::addPageHandler("logs", boost::bind(renderLogs, _1, _2));

   return Success();
}

} // namespace logs
} // namespace admin
} // namespace rstudio
