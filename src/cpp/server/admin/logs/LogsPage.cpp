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

Error renderLogs(const core::http::Request&, std::ostream& ostr)
{
   // render template
   std::map<std::string,std::string> vars;
   vars["datatable"] = LogsDataTable().tableHTML();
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
