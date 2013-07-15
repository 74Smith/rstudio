/*
 * RRDGraph.hpp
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
#include <string>

#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/Error.hpp>
#include <core/system/Process.hpp>

namespace monitor {
namespace rrd {

struct RRDGraphData
{

   RRDGraphData(const std::string& type, const std::string& value,
                const std::string& rrd, const std::string& dataseries,
                const std::string& func)
      : type(type), value(value), rrd(rrd), dataseries(dataseries), func(func)
   {
   }

   std::string type;
   std::string value;
   std::string rrd;
   std::string dataseries;
   std::string func;

};

struct RRDGraphArea
{

   RRDGraphArea(const std::string& value,
                const std::string& color,
                const std::string& label)
      : value(value), color(color), label(label), stack(false)
   {
   }

   std::string value;
   std::string color;
   std::string label;
   bool stack;

};

struct RRDGraphLine
{
   RRDGraphLine(int width,
                const std::string& value,
                const std::string& color,
                const std::string& label)
      : width(width), value(value), color(color), label(label), stack(false)
   {
   }

   int width;
   std::string value;
   std::string color;
   std::string label;
   bool stack;

};

struct RRDGraphPrint
{
   RRDGraphPrint(const std::string& value, const std::string& format)
      : value(value), format(format)
   {
   }

   std::string value;
   std::string format;

};

struct RRDGraphXport
{
   RRDGraphXport(const std::string& value)
   : value(value)
   {
   }

   std::string value;
   std::string label;

};

struct RRDBaseOptions
{
   RRDBaseOptions()
      : step(-1)
   {
   }

   std::string start;
   std::string end;
   int step;

   std::vector<RRDGraphData> data;
};

struct RRDDumpOptions : public RRDBaseOptions
{
   RRDDumpOptions()
      : maxrows(400), json(false)
   {
   }

   int maxrows;
   bool json;

   std::vector<RRDGraphXport> xports;
};

struct RRDGraphOptions : public RRDBaseOptions
{
   RRDGraphOptions()
      : height(250), width(800), rigid(false), slope(false)
   {
   }

   std::string title;
   std::string label;
   int height;
   int width;
   std::string upperLimit;
   std::string lowerLimit;
   bool rigid;
   bool slope;

   std::vector<RRDGraphArea> areas;
   std::vector<RRDGraphLine> lines;
   std::vector<RRDGraphPrint> prints;
};

typedef std::pair<boost::posix_time::ptime, double> RRDData;

struct RRDDataSeries
{
   explicit RRDDataSeries(const std::string& name)
      : name(name)
   {
   }

   std::string name;
   std::vector<RRDData> data;
};

class RRDGraph
{
public:
   RRDGraph(const std::string& rrdtoolBinary,
            const std::string& rrdPath,
            core::system::ProcessSupervisor* pSupervisor)
      : rrdtoolBinary_(rrdtoolBinary),
        rrdPath_(rrdPath),
        pSupervisor_(pSupervisor)
   {
   }

   core::Error render(
      const RRDGraphOptions& options,
      boost::function<void(const core::system::ProcessResult&)> onCompleted);

   core::Error render(const RRDGraphOptions& options,
                      core::system::ProcessResult* pResult);

   core::Error dump(
      const RRDDumpOptions& options,
      boost::function<void(const core::system::ProcessResult&)> onCompleted);

   core::Error dump(const RRDDumpOptions& options,
                    core::system::ProcessResult* pResult);


private:
   std::vector<std::string> buildGraphArgs(const RRDGraphOptions& options);

   std::vector<std::string> buildDumpArgs(const RRDDumpOptions& options);

   core::Error buildOptionsAndVerifyBinary(
                           core::system::ProcessOptions* pOptions);

   core::Error runRRD(
      const std::vector<std::string>& args,
      boost::function<void(const core::system::ProcessResult&)> onCompleted);

   core::Error runRRD(const std::vector<std::string>& args,
                      core::system::ProcessResult* pResult);

   std::string rrdtoolBinary_;
   std::string rrdPath_;
   core::system::ProcessSupervisor* pSupervisor_;
};

core::Error parseDump(const std::string& dump,
                      std::vector<RRDDataSeries>* pData);

} // namespace rrd
} // namespace monitor



#endif // MONITOR_RRD_RRDGRAPH_HPP
