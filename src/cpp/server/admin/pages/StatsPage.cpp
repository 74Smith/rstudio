/*
 * StatsPage.cpp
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

#include "StatsPage.hpp"

#include <iostream>

#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/string.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/Process.hpp>
#include <core/DateTime.hpp>

#include <core/json/Json.hpp>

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
namespace stats {

namespace {

Error renderStatsPage(const core::http::Request& request, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return utils::renderTemplate("pages/stats.html", vars, ostr);
}

bool parseRrdGraphDataQueryArg(const std::string& value,
                               rrd::RRDBaseOptions* pOptions,
                               std::string* pParseError)
{
   // FORMAT: DEF,user,system.cpu,user,AVERAGE

   std::vector<std::string> parts;
   boost::split(parts, value, boost::is_any_of(","));

   // ensure number of parts is enough for RRDGraphData
   if (parts.size() < 5)
   {
      *pParseError = "Not enough arguments for DATA";
      return false;
   }

   // Create RRDGraphData
   rrd::RRDGraphData data(parts[0], parts[1], parts[2], parts[3], parts[4]);
   pOptions->data.push_back(data);

   return true;
}

bool parseRrdGraphAreaQueryArg(const std::string& value,
                               rrd::RRDGraphOptions* pGraphOptions,
                               std::string* pParseError)
{
   // FORMAT: idle,#4ECDC4,"Idle",STACK

   std::vector<std::string> parts;
   boost::split(parts, value, boost::is_any_of(","));

   // ensure number of parts is enough for RRDGraphArea
   if (parts.size() < 3)
   {
      *pParseError = "Not enough arguments for AREA";
      return false;
   }

   // create RRDGraphArea
   rrd::RRDGraphArea area(parts[0], parts[1], parts[2]);

   // parse additional area arguments
   if (parts.size() > 3)
   {
      for (size_t p = 3; p < parts.size(); p++)
      {
         std::string part = parts[p];
         if (part == "STACK")
         {
            area.stack = true;
         }
         else
         {
            boost::format errFmt("Unknown AREA argument: %s");
            *pParseError = boost::str(errFmt % part);
            return false;
         }
      }
   }

   pGraphOptions->areas.push_back(area);

   return true;
}

bool parseRrdGraphLineQueryArg(const std::string& value,
                               rrd::RRDGraphOptions* pGraphOptions,
                               std::string* pParseError)
{
   // FORMAT: 1,idle,#4ECDC4,"Idle",STACK

   std::vector<std::string> parts;
   boost::split(parts, value, boost::is_any_of(","));

   // ensure number of parts is enough for RRDGraphLine
   if (parts.size() < 4)
   {
      *pParseError = "Not enough arguments for LINE";
      return false;
   }

   int lineWidth = safe_convert::stringTo(parts[0], 1);

   // create RRDGraphLine
   rrd::RRDGraphLine line(lineWidth, parts[1], parts[2], parts[3]);

   // parse additional line arguments
   if (parts.size() > 4)
   {
      for (size_t p = 4; p < parts.size(); p++)
      {
         std::string part = parts[p];
         if (part == "STACK")
         {
            line.stack = true;
         }
         else
         {
            boost::format errFmt("Unknown LINE argument: %s");
            *pParseError = boost::str(errFmt % part);
            return false;
         }
      }
   }

   pGraphOptions->lines.push_back(line);

   return true;
}

bool parseRrdGraphXportQueryArg(const std::string& value,
                                rrd::RRDDumpOptions *pDumpOptions,
                                std::string* pParseError)
{
   std::vector<std::string> parts;
   boost::split(parts, value, boost::is_any_of(","));

   // ensure number of parts is enough for RRDGraphLine
   if (parts.size() < 1)
   {
      *pParseError = "Not enough arguments for XPORT";
      return false;
   }

   rrd::RRDGraphXport xport(parts[0]);

   // parse additional xport arguments
   if (parts.size() > 1)
   {
      xport.label = parts[1];
   }

   pDumpOptions->xports.push_back(xport);
   return true;
}

bool parseRrdDumpQueryArgs(const http::Request& request,
                           rrd::RRDDumpOptions* pDumpOptions,
                           std::string* pParseError)
{
   pDumpOptions->start = request.queryParamValue<std::string>("start","-5min");
   pDumpOptions->end = request.queryParamValue<std::string>("end","now");
   pDumpOptions->json = request.queryParamValue<bool>("json", false);

   BOOST_FOREACH(const http::Field& f, request.queryParams())
   {
      std::string name = f.first;
      std::string value = f.second;

      if(name == "data[]" )
      {
         if (!parseRrdGraphDataQueryArg(value, pDumpOptions, pParseError))
            return false;
      }
      else if (name == "xport[]")
      {
         if (!parseRrdGraphXportQueryArg(value, pDumpOptions, pParseError))
            return false;
      }
   }

   return true;
}

bool parseRrdGraphQueryArgs(const http::Request& request,
                            rrd::RRDGraphOptions* pGraphOptions,
                            std::string* pParseError)
{

   pGraphOptions->title = request.queryParamValue("title");
   pGraphOptions->height = request.queryParamValue("height", 250);
   pGraphOptions->width = request.queryParamValue("width", 800);
   pGraphOptions->start = request.queryParamValue<std::string>("start",
                                                               "-1days");
   pGraphOptions->end = request.queryParamValue<std::string>("end",
                                                             "now");
   pGraphOptions->upperLimit = request.queryParamValue("upperlimit");
   pGraphOptions->lowerLimit = request.queryParamValue("lowerlimit");
   pGraphOptions->slope = request.queryParamValue<bool>("slope", false);
   pGraphOptions->rigid = request.queryParamValue<bool>("rigid", false);
   pGraphOptions->label = request.queryParamValue("label");

   BOOST_FOREACH(const http::Field& f, request.queryParams())
   {
      std::string name = f.first;
      std::string value = f.second;

      if(name == "data[]")
      {
         if (!parseRrdGraphDataQueryArg(value, pGraphOptions, pParseError))
            return false;
      }
      else if (name == "area[]")
      {
         if (!parseRrdGraphAreaQueryArg(value, pGraphOptions, pParseError))
            return false;
      }
      else if (name == "line[]")
      {
         if (!parseRrdGraphLineQueryArg(value, pGraphOptions, pParseError))
            return false;
      }
   }

   return true;
}

bool parseRrdStatQueryArg(const std::string& value,
                          rrd::RRDDumpOptions *pDumpOptions,
                          std::string* pParseError)
{
   // FORMAT: system.cpu,idle,AVERAGE
   // FORMAT: rrd, name, func
   std::vector<std::string> parts;
   boost::split(parts, value, boost::is_any_of(","));

   // ensure number of parts is enough for RRDGraphLine
   if (parts.size() < 3)
   {
      *pParseError = "Not enough arguments";
      return false;
   }

   std::string rrd = parts[0];
   std::string name = parts[1];
   std::string func = parts[2];

   rrd::RRDGraphData data("DEF", name, rrd, name, func);
   pDumpOptions->data.push_back(data);

   rrd::RRDGraphXport xport(name);
   xport.label = name;
   pDumpOptions->xports.push_back(xport);

   return true;
}

bool parseRrdStatsRequestQueryArgs(const http::Request& request,
                                   rrd::RRDDumpOptions* pDumpOptions,
                                   std::string* pParseError)
{
   pDumpOptions->start = request.queryParamValue<std::string>("start", "-5min");
   pDumpOptions->end = request.queryParamValue<std::string>("end", "now");

   BOOST_FOREACH(const http::Field& f, request.queryParams())
   {
      std::string name = f.first;
      std::string value = f.second;

      if(name == "stat[]")
      {
         if (!parseRrdStatQueryArg(value, pDumpOptions, pParseError))
            return false;
      }
   }

   return true;
}

json::Object dumpDataToJson(const rrd::RRDData& data)
{
   json::Object dataJson;
   dataJson["x"] = date_time::secondsSinceEpoch(data.first);

   if (std::isnan(data.second))
   {
      dataJson["y"] = 0;
   }
   else
   {
      dataJson["y"] = data.second;
   }
   return dataJson;
}

json::Object dumpDataSeriesToJson(const rrd::RRDDataSeries& series)
{
   json::Object seriesJson;
   seriesJson["name"] = series.name;
   json::Array seriesDataJson;
   std::transform(series.data.begin(),
                  series.data.end(),
                  std::back_inserter(seriesDataJson),
                  dumpDataToJson);
   seriesJson["data"] = seriesDataJson;

   return seriesJson;
}

json::Array dumpToJson(const std::vector<rrd::RRDDataSeries>& pData)
{
   json::Array dumpJson;
   std::transform(pData.begin(),
                  pData.end(),
                  std::back_inserter(dumpJson),
                  dumpDataSeriesToJson);
   return dumpJson;
}

void onRrdGraphCompleted(
         boost::shared_ptr<core::http::AsyncConnection> pConnection,
         const core::system::ProcessResult& result)
{
   if (result.exitStatus != EXIT_SUCCESS)
   {
      pConnection->response().setError(http::status::InternalServerError,
                                       result.stdErr);
      pConnection->writeResponse();
   }
   else
   {
      pConnection->response().setContentType("image/png");
      pConnection->response().setCacheableBody(result.stdOut,
                                               pConnection->request());
      pConnection->writeResponse();
   }
}

void handleRrdGraphRequest(
               boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const core::http::Request& request = pConnection->request();
   core::http::Response* pResponse = &pConnection->response();

   rrd::RRDGraphOptions graphOptions;
   std::string parseError;
   if (!parseRrdGraphQueryArgs(request, &graphOptions, &parseError))
   {
      pResponse->setError(http::status::BadRequest, parseError);
      pConnection->writeResponse();
      return;
   }

   // create RRDGraph
   rrd::RRDGraph graph(admin::options().rrdRrdtoolBinary(),
                       admin::options().rrdPath().absolutePath(),
                       &admin::utils::processSupervisor());

   // render RDDGraph and capture output
   Error error = graph.render(graphOptions,
                              boost::bind(onRrdGraphCompleted,
                                          pConnection, _1));
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
}

void onRrdDumpCompleted(
         boost::shared_ptr<core::http::AsyncConnection> pConnection,
         const core::system::ProcessResult& result)
{
   if (result.exitStatus != EXIT_SUCCESS)
   {
      pConnection->response().setError(http::status::InternalServerError,
                                       result.stdErr);
      pConnection->writeResponse();
      return;
   }

   // parse RRDGraph dump
   std::vector<rrd::RRDDataSeries> data;
   Error error = rrd::parseDump(result.stdOut, &data);
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
   else
   {
      // convert dump data to JSON
      std::stringstream ss;
      json::writeFormatted(dumpToJson(data), ss);

      // return dump data
      pConnection->response().setContentType("application/json");
      pConnection->response().setCacheableBody(ss.str(),
                                               pConnection->request());
      pConnection->writeResponse();
   }
}


void handleRrdDumpRequest(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const core::http::Request& request = pConnection->request();
   core::http::Response* pResponse = &pConnection->response();

   // Parse query args for RRDDumpOptions
   rrd::RRDDumpOptions dumpOptions;
   std::string parseError;
   if (!parseRrdDumpQueryArgs(request, &dumpOptions, &parseError))
   {
      pResponse->setError(http::status::BadRequest, parseError);
      pConnection->writeResponse();
      return;
   }

   // create RRDGraph
   rrd::RRDGraph graph(admin::options().rrdRrdtoolBinary(),
                       admin::options().rrdPath().absolutePath(),
                       &admin::utils::processSupervisor());

   // dump RDDGraph and capture output
   Error error = graph.dump(dumpOptions,
                            boost::bind(onRrdDumpCompleted, pConnection, _1));

   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
}

void onRrdStatsCompleted(
         boost::shared_ptr<core::http::AsyncConnection> pConnection,
         const core::system::ProcessResult& result)
{
   if (result.exitStatus != EXIT_SUCCESS)
   {
      pConnection->response().setError(http::status::InternalServerError,
                                       result.stdErr);
      pConnection->writeResponse();
      return;
   }

   // parse RRDGraph dump
   std::vector<rrd::RRDDataSeries> data;
   Error error = rrd::parseDump(result.stdOut, &data);
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
   else
   {
      // convert stats to JSON
      std::stringstream ss;
      json::writeFormatted(dumpToJson(data), ss);

      pConnection->response().setContentType("application/json");
      pConnection->response().setCacheableBody(ss.str(),
                                               pConnection->request());
      pConnection->writeResponse();
   }
}


void handleRrdStatsRequest(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const core::http::Request& request = pConnection->request();
   core::http::Response* pResponse = &pConnection->response();

   // Parse query args for RRDDumpArgs
   rrd::RRDDumpOptions dumpOptions;
   std::string parseError;
   if (!parseRrdStatsRequestQueryArgs(request, &dumpOptions, &parseError))
   {
      pResponse->setError(http::status::BadRequest, parseError);
      pConnection->writeResponse();
      return;
   }

   // create RRDGraph
   rrd::RRDGraph graph(admin::options().rrdRrdtoolBinary(),
                       admin::options().rrdPath().absolutePath(),
                       &admin::utils::processSupervisor());

   // dump RDDGraph and capture output
   Error error = graph.dump(dumpOptions,
                            boost::bind(onRrdStatsCompleted, pConnection, _1));
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
}

} // anonymous namespace

Error initialize()
{
   // REST endpoints
   admin::addHandler("rrd/graph", handleRrdGraphRequest);
   admin::addHandler("rrd/dump", handleRrdDumpRequest);
   admin::addHandler("rrd/stats", handleRrdStatsRequest);

   // page handler for stats
   admin::addPageHandler("stats", renderStatsPage);

   return Success();
}

} // namespace stats
} // namespace pages
} // namespace admin
