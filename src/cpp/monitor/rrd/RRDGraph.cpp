/*
 * RRDGraph.cpp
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

#include <monitor/rrd/RRDGraph.hpp>

#include <boost/format.hpp>
#include <boost/foreach.hpp>
#include <boost/lexical_cast.hpp>

#include <core/DateTime.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/SafeConvert.hpp>

#include <core/rapidxml/rapidxml.hpp>

using namespace core;

namespace monitor {
namespace rrd {

namespace {

std::string rrdGraphOptionArg(const std::string& name,
                              const std::string& value)
{
   boost::format fmt("--%s=%s");
   return boost::str(fmt % name % value);
}

std::string rrdGraphOptionArg(const std::string& name, int value)
{
   boost::format fmt("--%s=%d");
   return boost::str(fmt % name % value);
}

std::string rrdGraphOptionArg(const std::string& name, bool value)
{
   std::string arg;
   if (value)
   {
      boost::format fmt("--%s");
      arg = boost::str(fmt % name);
   }
   return arg;
}

std::string rrdGraphDataArg(const RRDGraphData& data)
{
   boost::format dataFormat("%1%:%2%=%3%.rrd:%4%:%5%");
   std::string arg = boost::str(dataFormat % data.type
                                           % data.value
                                           % data.rrd
                                           % data.dataseries
                                           % data.func);
   return arg;
}

std::string rrdGraphLineArg(const RRDGraphLine& line)
{
   boost::format lineFormat("LINE%1%:%2%%3%:%4%");
   std::string arg = boost::str(lineFormat % line.width
                                           % line.value
                                           % line.color
                                           % line.label);
   if (line.stack)
   {
      arg += ":STACK";
   }
   return arg;
}

std::string rrdGraphAreaArg(const RRDGraphArea& area)
{
   boost::format areaFormat("AREA:%1%%2%:%3%");
   std::string arg = boost::str(areaFormat % area.value
                                           % area.color
                                           % area.label);
   if (area.stack)
   {
      arg += ":STACK";
   }
   return arg;
}

std::string rrdGraphPrintArg(const RRDGraphPrint& print)
{
   boost::format areaFormat("PRINT:%1%:%2%");
   std::string arg = boost::str(areaFormat % print.value
                                           % print.format);
   return arg;
}

std::string rrdGraphXportArg(const RRDGraphXport& xport)
{
   boost::format areaFormat("XPORT:%1%");
   std::string arg = boost::str(areaFormat % xport.value);

   if (!xport.label.empty())
   {
      arg += boost::str(boost::format(":%s") % xport.label);
   }
   return arg;
}

std::string node_value(rapidxml::xml_node<>* pNode, const std::string& nodeName)
{
   using namespace rapidxml;

   xml_node<>* pChild = pNode->first_node(nodeName.c_str());
   if (!pChild)
      return std::string();

   return pChild->value();
}

Error parseDumpXml(const std::string& data,
                  std::string* pDataBuffer,
                  rapidxml::xml_document<>* pDoc)
{
   // copy data into buffer
   pDataBuffer->reserve(data.size() + 1);
   std::copy(data.begin(), data.end(), std::back_inserter(*pDataBuffer));
   pDataBuffer->push_back('\0'); // null terminator

   try
   {
      pDoc->parse<0>(&((*pDataBuffer)[0]));
   }
   catch (rapidxml::parse_error &)
   {
      return systemError(boost::system::errc::protocol_error,
            "Could not parse XML", ERROR_LOCATION);
   }

   return Success();
}

Error parseDumpXmlMeta(rapidxml::xml_document<>* pDoc,
                       unsigned long* pStart,
                       unsigned long* pEnd,
                       int* pStep,
                       int* pRows,
                       int* pCols,
                       std::vector<std::string>* pLegend)
{
   using namespace rapidxml;

   xml_node<>* pRootNode = pDoc->first_node("xport");
   if (pRootNode != NULL)
   {
      xml_node<>* pMetaNode = pRootNode->first_node("meta");
      if (pMetaNode != NULL)
      {
         // parse meta data nodes
         std::string start, end, step, rows, cols;
         start = node_value(pMetaNode, "start");
         end = node_value(pMetaNode, "end");
         step = node_value(pMetaNode, "step");
         rows = node_value(pMetaNode, "rows");
         cols = node_value(pMetaNode, "columns");

         try
         {
           *pStart = boost::lexical_cast<unsigned long>(start);
           *pEnd = boost::lexical_cast<unsigned long>(end);
           *pStep = boost::lexical_cast<int>(step);
           *pRows = boost::lexical_cast<int>(rows);
           *pCols = boost::lexical_cast<int>(cols);
         }
         catch(boost::bad_lexical_cast &)
         {
            return systemError(boost::system::errc::invalid_argument,
                  "Bad cast parsing XML", ERROR_LOCATION);
         }

         // iterate all legend entry nodes
         xml_node<>* pLegendNode = pMetaNode->first_node("legend");
         for (xml_node<> *entry = pLegendNode->first_node();
               entry; entry = entry->next_sibling("entry"))
         {
            pLegend->push_back(std::string(entry->value()));
         }
      }
   }

   return Success();
}

Error parseDumpXmlData(rapidxml::xml_document<>* pDoc,
                       std::vector<RRDDataSeries>* pData)
{
   using namespace rapidxml;

   xml_node<>* pRootNode = pDoc->first_node("xport");
   if (pRootNode != NULL)
   {
      xml_node<>* pDataNode = pRootNode->first_node("data");
      if (pDataNode != NULL)
      {
         // iterate all rows
         for (xml_node<> *row = pDataNode->first_node();
              row; row = row->next_sibling())
         {

            // Parse row timestamp
            std::string t = node_value(row, "t");
            boost::posix_time::ptime timestamp;
            try
            {
               timestamp = core::date_time::timeFromSecondsSinceEpoch(
                     boost::lexical_cast<double>(t));
            }
            catch(boost::bad_lexical_cast &)
            {
               Error error = systemError(boost::system::errc::invalid_argument,
                     "Bad cast parsing XML", ERROR_LOCATION);
               error.addProperty("xml-node", t);
               return error;
            }

            // iterate all values
            int col = 0;
            for (xml_node<>* val = row->first_node("v");
                 val; val = val->next_sibling("v"))
            {
               // Parse data value
               std::string v = std::string(val->value());
               double value;
               try
               {
                  value = boost::lexical_cast<double>(v);
               }
               catch(boost::bad_lexical_cast &)
               {
                  Error error = systemError(boost::system::errc::invalid_argument,
                        "Bad cast parsing XML", ERROR_LOCATION);
                  error.addProperty("xml-node", v);
                  return error;
               }

               // Add data to series
               (*pData)[col++].data.push_back(RRDData(timestamp, value));
            }
         }
      }
   }

   return Success();
}

} // anonymous namespace



Error RRDGraph::render(
   const RRDGraphOptions& options,
   boost::function<void(const core::system::ProcessResult&)> onCompleted)
{
   std::vector<std::string> args = buildGraphArgs(options);
   return runRRD(args, onCompleted);
}


Error RRDGraph::render(const RRDGraphOptions& options,
                       core::system::ProcessResult* pResult)
{
   return runRRD(buildGraphArgs(options), pResult);
}

Error RRDGraph::dump(
   const RRDDumpOptions& options,
   boost::function<void(const core::system::ProcessResult&)> onCompleted)
{
   std::vector<std::string> args = buildDumpArgs(options);
   return runRRD(args, onCompleted);
}


Error RRDGraph::dump(const RRDDumpOptions& options,
                     core::system::ProcessResult* pResult)
{
   return runRRD(buildDumpArgs(options), pResult);
}


Error RRDGraph::buildOptionsAndVerifyBinary(
                              core::system::ProcessOptions* pOptions)
{
   // options for rrdtool call
   *pOptions = core::system::ProcessOptions();
   pOptions->workingDir = FilePath(rrdPath_);

   // ensure rrdtool exists (failure to exec after a fork can have
   // consequences for the ioservice -- we haven't yet figured out
   // a general solution for this so for now the safe course is to
   // make sure the exec will succeed up front)
   if (!FilePath(rrdtoolBinary_).exists())
      return core::pathNotFoundError(rrdtoolBinary_, ERROR_LOCATION);
   else
      return Success();
}

Error RRDGraph::runRRD(
   const std::vector<std::string>& args,
   boost::function<void(const core::system::ProcessResult&)> onCompleted)
{
   // options for rrdtool call
   system::ProcessOptions options;
   Error error = buildOptionsAndVerifyBinary(&options);
   if (error)
      return error;

   // run rrd and capture output
   pSupervisor_->runProgram(rrdtoolBinary_,
                            args,
                            "",
                            options,
                            onCompleted);
   return Success();
}

Error RRDGraph::runRRD(const std::vector<std::string>& args,
                       core::system::ProcessResult* pResult)
{
   // options for rrdtool call
   system::ProcessOptions options;
   Error error = buildOptionsAndVerifyBinary(&options);
   if (error)
      return error;

   return core::system::runProgram(rrdtoolBinary_, args, "", options, pResult);
}

std::vector<std::string> RRDGraph::buildGraphArgs(
                                            const RRDGraphOptions& options)
{
   std::vector<std::string> args;
   args.push_back("graph");

   // output to stdout
   args.push_back("-");

   // output image as PNG
   args.push_back(rrdGraphOptionArg("imgformat", std::string("PNG")));

   // required args
   std::string width_arg = rrdGraphOptionArg("width", options.width);
   args.push_back(width_arg);

   std::string height_arg = rrdGraphOptionArg("height", options.height);
   args.push_back(height_arg);

   std::string start_arg = rrdGraphOptionArg("start", options.start);
   args.push_back(start_arg);

   std::string end_arg = rrdGraphOptionArg("end", options.end);
   args.push_back(end_arg);

   // optional args
   if (options.step > 0)
   {
      args.push_back(rrdGraphOptionArg("step", options.step));
   }

   if (!options.title.empty())
   {
      args.push_back(rrdGraphOptionArg("title", options.title));
   }

   if (!options.lowerLimit.empty())
   {
      args.push_back(rrdGraphOptionArg("lower-limit", options.lowerLimit));
   }

   if (!options.upperLimit.empty())
   {
      args.push_back(rrdGraphOptionArg("upper-limit", options.upperLimit));
   }

   if (options.slope)
   {
      args.push_back(rrdGraphOptionArg("slope-mode", options.slope));
   }

   if (options.rigid)
   {
      args.push_back(rrdGraphOptionArg("rigid", options.rigid));
   }

   if (!options.label.empty())
   {
      args.push_back(rrdGraphOptionArg("vertical-label",
                                       options.label));
   }

   BOOST_FOREACH(RRDGraphData data, options.data)
   {
      args.push_back(rrdGraphDataArg(data));
   }

   BOOST_FOREACH(RRDGraphLine line, options.lines)
   {
      args.push_back(rrdGraphLineArg(line));
   }

   BOOST_FOREACH(RRDGraphArea area, options.areas)
   {
      args.push_back(rrdGraphAreaArg(area));
   }

   BOOST_FOREACH(RRDGraphPrint print, options.prints)
   {
      args.push_back(rrdGraphPrintArg(print));
   }

   return args;
}

std::vector<std::string> RRDGraph::buildDumpArgs(const RRDDumpOptions& options)
{
   std::vector<std::string> args;
   args.push_back("xport");

   if (!options.start.empty())
   {
      std::string start_arg = rrdGraphOptionArg("start", options.start);
      args.push_back(start_arg);
   }

   if (!options.end.empty())
   {
      std::string end_arg = rrdGraphOptionArg("end", options.end);
      args.push_back(end_arg);
   }

   if (options.maxrows > 0)
   {
      std::string maxrows_arg = rrdGraphOptionArg("maxrows", options.maxrows);
      args.push_back(maxrows_arg);
   }

   if (options.step > 0)
   {
      args.push_back(rrdGraphOptionArg("step", options.step));
   }

   if (options.json)
   {
      args.push_back(rrdGraphOptionArg("json", options.json));
   }

   BOOST_FOREACH(RRDGraphData data, options.data)
   {
      args.push_back(rrdGraphDataArg(data));
   }

   BOOST_FOREACH(RRDGraphXport xport, options.xports)
   {
      args.push_back(rrdGraphXportArg(xport));
   }

   return args;
}

Error parseDump(const std::string& dump, std::vector<RRDDataSeries>* pData)
{
   // Parse RRD dump XML document
   rapidxml::xml_document<> doc;
   std::string dataBuffer;
   Error error = rrd::parseDumpXml(dump, &dataBuffer, &doc);
   if (error)
   {
      return error;
   }

   // Parse RRD dump metadata
   unsigned long start, end;
   int step, rows, cols;
   std::vector<std::string> legend;
   error = parseDumpXmlMeta(&doc, &start, &end, &step, &rows, &cols, &legend);
   if (error)
   {
      return error;
   }

   // Create RRDDataSeries per column
   for (int c = 0; c < cols; c++)
   {
      pData->push_back(RRDDataSeries(legend[c]));
   }

   // Parse RRD dump data
   error = parseDumpXmlData(&doc, pData);
   if (error)
   {
      return error;
   }

   return Success();
}

} // namespace rrd
} // namespace monitor




