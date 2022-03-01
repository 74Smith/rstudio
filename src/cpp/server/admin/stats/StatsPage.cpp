/*
 * StatsPage.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <admin/stats/StatsPage.hpp>

#include <boost/bind/bind.hpp>

#include <core/BoostThread.hpp>
#include <core/text/TemplateFilter.hpp>

#include <monitor/rrd/RRDExport.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminRouter.hpp>

using namespace rstudio::core;
using namespace rstudio::monitor;
using namespace boost::placeholders;

namespace rstudio {
namespace admin {
namespace stats {

namespace {

Error renderStatsPage(const core::http::Request& request, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   vars["charts"] = admin::utils::importChartsHTML();
   vars["cores"] = safe_convert::numberToString(
                                     boost::thread::hardware_concurrency());
   FilePath statsTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/stats.html");
   return core::text::renderTemplate(statsTemplate, vars, ostr);
}

} // anonymous namespace

Error initializeStatsPage()
{
   // REST endpoints
   using boost::bind;
   using namespace monitor::rrd;
   admin::addHandler("rrd/flot", bind(handleRrdFlotRequest,
                                      &admin::utils::rrdGraph(), _1));
   admin::addHandler("rrd/rickshaw", bind(handleRrdRickshawRequest,
                                          &admin::utils::rrdGraph(), _1));
   admin::addHandler("rrd/graph", bind(handleRrdGraphRequest,
                                       &admin::utils::rrdGraph(), _1));

   // page handler for stats
   admin::addPageHandler("stats", renderStatsPage);

   return Success();
}

} // namespace stats
} // namespace admin
} // namespace rstudio
