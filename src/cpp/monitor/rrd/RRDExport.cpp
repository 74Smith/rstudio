/*
 * RRDExport.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <monitor/rrd/RRDExport.hpp>

#include <iostream>

#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/string.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/Process.hpp>
#include <core/DateTime.hpp>

#include <shared_core/json/Json.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <server_core/http/HeaderConstants.hpp>

#include <monitor/rrd/RRDGraph.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace monitor {
namespace rrd {

namespace {

bool parseRrdGraphDataQueryArg(const std::string& value,
                               rrd::RRDBaseOptions* pOptions,
                               std::string* pParseError)
{
   // FORMAT: DEF,user,system.cpu.usage,user,AVERAGE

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
   pDumpOptions->preserveNan = request.queryParamValue<bool>("preserveNan", false);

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



json::Value dataToRickshawJson(const rrd::RRDData& data)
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

json::Value dataToFlotJson(const rrd::RRDData& data)
{
   json::Array dataJson;
   dataJson.push_back(json::Value(date_time::millisecondsSinceEpoch(data.first)));
   if (std::isnan(data.second))
      dataJson.push_back(json::Value(0));
   else
      dataJson.push_back(json::Value(data.second));
   return dataJson;
}

json::Value dataToFlotJsonNan(const rrd::RRDData& data)
{
   json::Array dataJson;
   dataJson.push_back(json::Value(date_time::millisecondsSinceEpoch(data.first)));
   if (std::isnan(data.second))
      dataJson.push_back(json::Value("NaN"));
   else
      dataJson.push_back(json::Value(data.second));
   return dataJson;
}

struct DataToJson
{
   std::string nameField;
   boost::function<json::Value(const rrd::RRDData&)> transformer;
};

DataToJson rickshawDataToJson()
{
   DataToJson rickshaw;
   rickshaw.nameField = "name";
   rickshaw.transformer = dataToRickshawJson;
   return rickshaw;
}

DataToJson flotDataToJson()
{
   DataToJson flot;
   flot.nameField = "label";
   flot.transformer = dataToFlotJson;
   return flot;
}

json::Object dumpDataSeriesToJson(const rrd::RRDDataSeries& series,
                                  DataToJson dataToJson)
{
   json::Object seriesJson;
   seriesJson[dataToJson.nameField] = series.name;
   json::Array seriesDataJson;
   std::transform(series.data.begin(),
                  series.data.end(),
                  std::back_inserter(seriesDataJson),
                  dataToJson.transformer);
   seriesJson["data"] = seriesDataJson;

   return seriesJson;
}


json::Array dumpToJson(const std::vector<rrd::RRDDataSeries>& pData,
                       DataToJson dataToJson)
{
   json::Array dumpJson;
   std::transform(pData.begin(),
                  pData.end(),
                  std::back_inserter(dumpJson),
                  boost::bind(dumpDataSeriesToJson, _1, dataToJson));
   return dumpJson;
}

std::string rrdFiles(const rrd::RRDDumpOptions& options)
{
   std::ostringstream ostr;
   BOOST_FOREACH(const RRDGraphData& data, options.data)
   {
      ostr << data.rrd << ":";
   }
   return ostr.str();
}

void onRrdDumpCompleted(
         boost::shared_ptr<core::http::AsyncConnection> pConnection,
         const core::system::ProcessResult& result,
         rrd::RRDDumpOptions dumpOptions,
         DataToJson dataToJson)
{
   if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Rrd dump error: " + result.stdErr);
      pConnection->response().setError(http::status::InternalServerError,
                                       "Internal Server Error");
      pConnection->writeResponse();
      return;
   }

   // parse RRDGraph dump
   std::vector<rrd::RRDDataSeries> data;
   Error error = rrd::parseDump(result.stdOut, &data);
   if (error)
   {
      error.addProperty("rrd", rrdFiles(dumpOptions));
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
   else
   {
      // convert dump data to json an return it
      pConnection->response().setContentType("application/json");
      pConnection->response().setCacheableBody(dumpToJson(data, dataToJson).writeFormatted(),
                                               pConnection->request());

      // do not refresh credentials since data is updated automatically
      pConnection->response().addHeader(kRStudioRpcRefreshAuthCreds, "0");

      pConnection->writeResponse();
   }
}


void handleRrdDumpRequest(
         RRDGraph* pRRDGraph,
         boost::shared_ptr<core::http::AsyncConnection> pConnection,
         DataToJson dataToJson)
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

   // If we want to preserve Nan values, switch transformers
   if (dumpOptions.preserveNan)
   {
      dataToJson.transformer = dataToFlotJsonNan;
   }

   // dump RDDGraph and capture output
   Error error = pRRDGraph->dump(
                              dumpOptions,
                              boost::bind(onRrdDumpCompleted, pConnection, _1,
                                          dumpOptions, dataToJson));

   if (error)
   {
      error.addProperty("rrd", rrdFiles(dumpOptions));
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
}

void onRrdGraphCompleted(
         boost::shared_ptr<core::http::AsyncConnection> pConnection,
         const core::system::ProcessResult& result)
{
   if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Rrd Graph error: " + result.stdErr);
      pConnection->response().setError(http::status::InternalServerError,
                                       "Internal Server Error");
      pConnection->writeResponse();
   }
   else
   {
      pConnection->response().setContentType("image/png");
      pConnection->response().setCacheableBody(result.stdOut,
                                               pConnection->request());

      // do not refresh credentials since graphs are updated automatically
      pConnection->response().addHeader(kRStudioRpcRefreshAuthCreds, "0");

      pConnection->writeResponse();
   }
}



} // anonymous namespace


void handleRrdFlotRequest(
         RRDGraph* pRRDGraph,
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   handleRrdDumpRequest(pRRDGraph, pConnection, flotDataToJson());
}

void handleRrdRickshawRequest(
         RRDGraph* pRRDGraph,
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   handleRrdDumpRequest(pRRDGraph, pConnection, rickshawDataToJson());
}

void handleRrdGraphRequest(
         RRDGraph* pRRDGraph,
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

   // render RDDGraph and capture output
   Error error = pRRDGraph->render(graphOptions,
                                   boost::bind(onRrdGraphCompleted,
                                               pConnection, _1));
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
}





} // namespace rrd
} // namespace monitor
} // namespace rstudio




