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

#include <core/system/ShellUtils.hpp>
#include <core/SafeConvert.hpp>

using namespace core;

namespace monitor {
namespace rrd {

namespace {

std::string rrdGraphOptionArg(const std::string& name,
                              const std::string& value)
{
   boost::format fmt("--%s=%s");
   std::string arg = boost::str(fmt % name % value);
   return arg;
}

std::string rrdGraphOptionArg(const std::string& name, int value)
{
   std::string arg;
   boost::format fmt("--%s=%d");
   arg = boost::str(fmt % name % value);
   return arg;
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
   if (line.stack) {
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
   if (area.stack) {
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

} // anonymous namespace

Error RRDGraph::renderGraph(const RRDGraphOptions& options,
                            system::ProcessResult* pResult)
{
   std::vector<std::string> args = prepareArguments(options);

   Error error = runRRD(args, pResult);

   return error;
}

Error RRDGraph::runRRD(std::vector<std::string> args,
                       system::ProcessResult* pResult)
{
   // options for rrdtool call
   system::ProcessOptions options;
   options.workingDir = FilePath(rrdPath_);

   BOOST_FOREACH(std::string arg, args) {
      std::cerr << arg << " ";
   }
   std::cerr << std::endl;

   // run rrd and capture output
   Error error = core::system::runProgram(rrdtoolBinary_, args,
                                          "", options, pResult);

   return error;
}

std::vector<std::string> RRDGraph::prepareArguments(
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

   BOOST_FOREACH(RRDGraphPrint print, options.prints) {
      args.push_back(rrdGraphPrintArg(print));
   }

   return args;
}

} // namespace rrd
} // namespace monitor




