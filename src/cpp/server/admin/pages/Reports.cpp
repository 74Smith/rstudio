/*
 * Reports.cpp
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

#include "Reports.hpp"

#include <boost/foreach.hpp>
#include <boost/algorithm/string.hpp>

#include <iostream>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/Process.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>

#include <monitor/rrd/RRDGraph.hpp>

using namespace core;
using namespace monitor;

namespace admin {
namespace pages {
namespace reports {

namespace {

enum errc_t {
   InvalidDataFormat = 1,
   InvalidAreaFormat = 2
};

Error renderOverviewPage(std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return utils::renderTemplate("pages/reports/overview.html", vars, ostr);
}

Error parseRrdGraphDataQueryArg(const std::string& value,
                                rrd::RRDGraphOptions* pGraphOptions)
{
   // FORMAT: DEF,user,system.cpu,user,AVERAGE

   std::vector<std::string> parts;
   boost::split(parts, value, boost::is_any_of(","));

   // ensure number of parts is enough for RRDGraphData
   if (parts.size() < 5) {
      return Error();
   }

   // Create RRDGraphData
   rrd::RRDGraphData data(parts[0], parts[1], parts[2], parts[3], parts[4]);
   pGraphOptions->data.push_back(data);

   return Success();
}

Error parseRrdGraphAreaQueryArg(const std::string& value,
                                rrd::RRDGraphOptions* pGraphOptions)
{
   // FORMAT: idle,#4ECDC4,"Idle",STACK

   std::vector<std::string> parts;
   boost::split(parts, value, boost::is_any_of(","));

   // ensure number of parts is enough for RRDGraphArea
   if (parts.size() < 3) {
      return Error();
   }

   // create RRDGraphArea
   rrd::RRDGraphArea area(parts[0], parts[1], parts[2]);

   // parse additional area arguments
   if (parts.size() > 3) {
      for (unsigned int p = 3; p < parts.size(); p++) {
         std::string part = parts[p];
         if (part == std::string("STACK")) {
            area.stack = true;
         }
         else
         {
            return Error();
         }
      }
   }

   pGraphOptions->areas.push_back(area);

   return Success();
}

Error parseRrdGraphLineQueryArg(const std::string& value,
                                rrd::RRDGraphOptions* pGraphOptions)
{
   // FORMAT: 1,idle,#4ECDC4,"Idle",STACK

   std::vector<std::string> parts;
   boost::split(parts, value, boost::is_any_of(","));

   // ensure number of parts is enough for RRDGraphLine
   if (parts.size() < 4) {
      return Error();
   }

   int lineWidth = safe_convert::stringTo(parts[0], 1);

   // create RRDGraphLine
   rrd::RRDGraphLine line(lineWidth, parts[1], parts[2], parts[3]);

   // parse additional area arguments
   if (parts.size() > 4) {
      for (unsigned int p = 4; p < parts.size(); p++) {
         std::string part = parts[p];
         if (part == std::string("STACK")) {
            line.stack = true;
         }
         else
         {
            return Error();
         }
      }
   }

   pGraphOptions->lines.push_back(line);

   return Success();
}

Error parseRrdGraphQueryArgs(const http::Request& request,
                             rrd::RRDGraphOptions* pGraphOptions)
{

   pGraphOptions->title = request.queryParamValue("title", std::string());
   pGraphOptions->height = request.queryParamValue("height", 250);
   pGraphOptions->width = request.queryParamValue("width", 800);
   pGraphOptions->start = request.queryParamValue("start",
                                                  std::string("-1days"));
   pGraphOptions->end = request.queryParamValue("end", std::string("now"));
   pGraphOptions->upperLimit = request.queryParamValue("upperlimit",
                                                       std::string());
   pGraphOptions->lowerLimit = request.queryParamValue("lowerlimit",
                                                       std::string());
   pGraphOptions->slope = request.queryParamValue("slope", false);
   pGraphOptions->rigid = request.queryParamValue("rigid", false);
   pGraphOptions->label = request.queryParamValue("label", std::string());

   BOOST_FOREACH(http::Field f, request.queryParams()) {
         std::string name = f.first;
         std::string value = f.second;

         if(name == std::string("data[]"))
         {
            Error error = parseRrdGraphDataQueryArg(value, pGraphOptions);
            if (error)
            {
               LOG_ERROR(error);
               return error;
            }
         }
         else if (name == std::string("area[]"))
         {
            Error error = parseRrdGraphAreaQueryArg(value, pGraphOptions);
            if (error)
            {
               LOG_ERROR(error);
               return error;
            }
         }
         else if (name == std::string("line[]"))
         {
            Error error = parseRrdGraphLineQueryArg(value, pGraphOptions);
            if (error)
            {
               LOG_ERROR(error);
               return error;
            }
         }
   }

   return Success();
}

void handleRrdGraphRequest(const http::Request& request,
                           http::Response* pResponse)
{

   // Parse query args for RRDGraphOptions
   rrd::RRDGraphOptions graphOptions;
   Error error = parseRrdGraphQueryArgs(request, &graphOptions);
   if (error)
   {
      LOG_ERROR(error);
      pResponse->setError(http::status::BadRequest, error.summary());
      return;
   }

   // create RRDGraph
   rrd::RRDGraph rrdGraph(admin::options().rrdRrdtoolBinary(),
                          admin::options().rrdPath());

   // run rrd and capture output
   core::system::ProcessResult result;
   error = rrdGraph.renderGraph(graphOptions, &result);

   if (error)
   {
      LOG_ERROR(error);
      pResponse->setError(error);
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      pResponse->setError(http::status::InternalServerError, result.stdErr);
   }
   else
   {
      pResponse->setNoCacheHeaders();
      pResponse->setContentType("image/png");
      pResponse->setBody(result.stdOut);
   }
}

void handleRrdStatsRequest(const http::Request& request,
                            http::Response* pResponse)
{

}

} // anonymous namespace

Error initialize()
{
   // REST endpoints
   admin::addBlockingHandler("rrd/graph", handleRrdGraphRequest);
   admin::addBlockingHandler("rrd/stats", handleRrdStatsRequest);

   // page handlers for reports
   admin::addPageHandler("reports-overview", renderOverviewPage);

   return Success();
}

} // namespace reports
} // namespace pages
} // namespace admin
