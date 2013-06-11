/*
 * RRDTool.hpp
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

#ifndef MONITOR_RRD_RRDGRAPH_HPP
#define MONITOR_RRD_RRDGRAPH_HPP

#include <vector>

#include <boost/utility.hpp>

#include <core/Error.hpp>
#include <core/system/Process.hpp>

using namespace core;

namespace monitor {
namespace rrd{

struct RRDGraphData
{
   std::string type;
   std::string value;
   std::string rrd;
   std::string func;
   std::string dataseries;

};

struct RRDGraphArea
{

   std::string value;
   std::string color;
   std::string label;
   bool stack;

};

struct RRDGraphLine
{

   int width;
   std::string value;
   std::string color;
   std::string label;
   bool stack;

};

struct RRDGraphOptions
{

   RRDGraphOptions (const std::string& title)
      : title(title), start("-1day"), end("now"), step(-1), height(800),
        width(250), upperLimit(""), lowerLimit(""), verticalLabel("")
   {
   }

   std::string title;
   std::string start;
   std::string end;
   int step;
   int height;
   int width;
   std::string upperLimit;
   std::string lowerLimit;
   std::string verticalLabel;

   std::vector<RRDGraphData> data;
   std::vector<RRDGraphArea> areas;
   std::vector<RRDGraphLine> lines;
};

class RRDGraph : boost::noncopyable {

public:
   RRDGraph(const std::string rrdToolBinary,
            const std::string rrdWorkingDir)
      : rrdToolBinary_(rrdToolBinary), rrdWorkingDir_(rrdWorkingDir)
   {
   }

   Error renderGraph(const RRDGraphOptions& options,
                     system::ProcessResult* result);


private:

   std::vector<std::string> prepareArguments(const RRDGraphOptions& options);

   Error runRRD(std::vector<std::string> args, system::ProcessResult* result);

   std::string rrdToolBinary_;
   std::string rrdWorkingDir_;

};

} // namespace rrd
} // namespace monitor



#endif // MONITOR_RRD_RRDGRAPH_HPP
