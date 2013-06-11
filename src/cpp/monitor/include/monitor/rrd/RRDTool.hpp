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

#ifndef MONITOR_RRD_RRDTOOL_HPP
#define MONITOR_RRD_RRDTOOL_HPP

#include <string>
#include <queue>
#include <iosfwd>

#include <boost/utility.hpp>
#include <boost/function.hpp>

#include <boost/asio/streambuf.hpp>

#include <core/FilePath.hpp>
#include <core/DateTime.hpp>
#include <core/system/Process.hpp>

#include <monitor/metrics/Metric.hpp>

namespace monitor {
namespace rrd {

struct Command
{
   Command(const std::string& name,
           const std::vector<std::string>& args)
      : name(name), args(args)
   {
   }

   explicit Command(const std::string& name,
                    const std::string& arg = std::string())
      : name(name)
   {
      args.push_back(arg);
   }

   Command(const std::string& name,
           const std::string& arg1,
           const std::string& arg2)
      : name(name)
   {
      args.push_back(arg1);
      args.push_back(arg2);
   }

   // name of command to submit (e.g. create, update, fetch, etc.)
   std::string name;

   // command line arguments for command
   std::vector<std::string> args;
};

std::ostream& operator << (std::ostream& ostr, const Command& command);

struct CommandResponse
{
   explicit CommandResponse(const Command& command)
      : command(command)
   {
   }

   // original command that was submitted
   Command command;

   // boolean style syntax for checking response status
   typedef void (*unspecified_bool_type)();
   static void unspecified_bool_true() {}
   operator unspecified_bool_type() const
   {
      return !error.empty() ? 0 : unspecified_bool_true;
   }
   bool operator!() const
   {
      return !error.empty();
   }

   // error string if an error occurred
   std::string error;

   // time required to complete command
   boost::posix_time::time_duration userTime;
   boost::posix_time::time_duration systemTime;
};

class RRDTool : boost::noncopyable
{
public:
   RRDTool(const std::string& rrdtoolBinary,
           const std::string& rrdRootPath,
           int step,
           int heartbeat,
           int archiveOneMinute,
           int archiveFiveMinute,
           int archiveHourly,
           int archiveDaily)
      : rrdtoolBinary_(rrdtoolBinary),
        rrdRootPath_(rrdRootPath),
        step_(step),
        heartbeat_(heartbeat),
        archiveOneMinute_(archiveOneMinute),
        archiveFiveMinute_(archiveFiveMinute),
        archiveHourly_(archiveHourly),
        archiveDaily_(archiveDaily)
   {
   }

   // initialize the rrdtool service
   core::Error initialize();

   // high level interface to submit a metric
   void submitMetric(const metrics::Metric& metric);

   void submitMultiMetric(const metrics::MultiMetric& metric);


   // submit a command to rrdtool (low level interface)
   typedef boost::function<void(CommandResponse)> CommandResponseHandler;
   void submitCommand(const Command& command,
                      const CommandResponseHandler& onResponse =
                                                   CommandResponseHandler());

   // poll to submit commands and process responses
   void poll();

private:
   bool onContinue(core::system::ProcessOperations& process);
   void onStdout(const std::string& output);
   void onStderr(const std::string& output);
   void onExit(int exitStatus);

   void createRRDFile(const core::FilePath& rrdPath,
                      const metrics::MetricBase& metric,
                      const std::vector<std::string>& dsArgs);

   void updateRRDFile(const core::FilePath& rrdPath,
                      const metrics::MetricBase& metric,
                      const std::vector<double>& values);

   core::FilePath rrdPathForMetric(const metrics::Metric& metric);
   void createRRDFileForMetric(const core::FilePath& rrdPath,
                               const metrics::Metric& metric);
   void updateRRDFile(const core::FilePath& rrdPath,
                      const metrics::Metric& metric);

   core::FilePath rrdPathForMetric(const metrics::MultiMetric& metric);
   void createRRDFileForMetric(const core::FilePath& rrdPath,
                               const metrics::MultiMetric& metric);
   void updateRRDFile(const core::FilePath& rrdPath,
                      const metrics::MultiMetric& metric);

   template <typename T>
   void doSubmitMetric(const T& metric)
   {
      // create an rrd file if necessary
      core::FilePath rrdPath = rrdPathForMetric(metric);
      if (!rrdPath.exists())
         createRRDFileForMetric(rrdPath, metric);

      // update the database
      updateRRDFile(rrdPath, metric);
   }

private:
   std::string rrdtoolBinary_;
   core::FilePath rrdRootPath_;
   int step_; // seconds
   int heartbeat_; // seconds
   int archiveOneMinute_; // minutes
   int archiveFiveMinute_; // minutes
   int archiveHourly_; // hours
   int archiveDaily_; // days
   typedef std::pair<Command,CommandResponseHandler> CommandQueueItem;
   std::queue<CommandQueueItem> commandQueue_;
   std::queue<CommandQueueItem> runningCommandQueue_;
   boost::asio::streambuf outputBuffer_;
   core::system::ProcessSupervisor processSupervisor_;
};

} // namespace rrd
} // namespace monitor

#endif // MONITOR_RRD_RRDTOOL_HPP

