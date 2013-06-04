/*
 * RRDTool.cpp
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

#include <monitor/rrd/RRDTool.hpp>

#include <boost/bind.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/join.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/Process.hpp>
#include <core/system/ShellUtils.hpp>

using namespace core;

namespace monitor {
namespace rrd {
  
namespace {

CommandResponse parseCommandResponse(const Command& command,
                                     const std::string& output)
{
   CommandResponse response(command);

   if (boost::algorithm::starts_with(output, "OK"))
   {
      boost::regex re("^OK u:(\\d+\\.\\d{2}) s:(\\d+\\.\\d{2}).*$");
      boost::smatch match;
      if (boost::regex_match(output, match, re))
      {
         double userMs = safe_convert::stringTo<double>(match[1], 0.0) * 1000;
         response.userTime = boost::posix_time::milliseconds(userMs);
         double sysMs = safe_convert::stringTo<double>(match[2], 0.0) * 1000;
         response.systemTime = boost::posix_time::milliseconds(sysMs);
      }
      else
      {
         response.error = "Unexpected error for OK message: " + output;
      }
   }
   else if (boost::algorithm::starts_with(output, "ERROR"))
   {
      boost::regex re("^ERROR: (.*)$");
      boost::smatch match;
      if (boost::regex_match(output, match, re))
      {
         response.error = match[1];
      }
      else
      {
         response.error = "Unexpeced format for ERROR message: " + output;
      }
   }
   else
   {
      response.error = "Unexpected rrdtool output '" + output + "'";
   }

   return response;
}


void logCommandResponse(const CommandResponse& response)
{
   if (!response)
   {
      std::string command = response.command.name + " " +
                            boost::algorithm::join(response.command.args, " ");
      LOG_ERROR_MESSAGE("ERROR: " + response.error +
                        " (CMD: " + command + ")");
   }
}



} // anonymous namespace
   

Error RRDTool::initialize()
{
   // form command to rrdtool (tell it to wait for commands on stdin)
   shell_utils::ShellCommand rrdtoolCmd("rrdtool");
   rrdtoolCmd << "-";

   // use default options
   core::system::ProcessOptions options;

   // register callbacks
   core::system::ProcessCallbacks cb;
   cb.onContinue = boost::bind(&RRDTool::onContinue, this, _1);
   cb.onStdout = boost::bind(&RRDTool::onStdout, this, _2);
   cb.onStderr = boost::bind(&RRDTool::onStderr, this, _2);
   cb.onExit = boost::bind(&RRDTool::onExit, this, _1);

   // launch process
   return processSupervisor_.runCommand(rrdtoolCmd, options, cb);
}

void RRDTool::submitMetric(const metrics::Metric& metric,
                           const MetricToCommands& metricToCommands)
{
   std::vector<Command> commands = metricToCommands(metric);
   BOOST_FOREACH(const Command& command, commands)
   {
      submitCommand(command, logCommandResponse);
   }
}



void RRDTool::submitCommand(const Command& command,
                            const CommandResponseHandler& onResponse)
{
   commandQueue_.push(std::make_pair(command, onResponse));
}

void RRDTool::poll()
{
   processSupervisor_.poll();
}

bool RRDTool::onContinue(core::system::ProcessOperations& process)
{
   while(!commandQueue_.empty())
   {
      // get the command
      CommandQueueItem item = commandQueue_.front();
      commandQueue_.pop();

      // send it to rrd
      Command command = item.first;
      std::ostringstream ostr;
      ostr << command.name << " "
           << boost::algorithm::join(command.args, " ")
           << std::endl;
      process.writeToStdin(ostr.str(), false);

      // register it as a running command
      runningCommandQueue_.push(item);
   }

   return true;
}

void RRDTool::onStdout(const std::string& output)
{
   // append to output buffer
   std::ostream os(&outputBuffer_);
   os << output;

   // read from output buffer
   std::istream is(&outputBuffer_);
   std::string line;
   while (std::getline(is, line))
   {
      // determine command we are answering and get it's response handler
      if (!runningCommandQueue_.empty())
      {
         // get the command and the response handler
         CommandQueueItem item = runningCommandQueue_.front();
         runningCommandQueue_.pop();
         Command command = item.first;
         CommandResponseHandler handler = item.second;

         // call the handler if one was provided
         if (handler)
            handler(parseCommandResponse(command, line));
      }
      else
      {
         LOG_WARNING_MESSAGE("Unexpected output line from rrdtool: " + line);
      }
   }
}

void RRDTool::onStderr(const std::string& output)
{
   LOG_ERROR_MESSAGE(output);
}

void RRDTool::onExit(int exitStatus)
{
   LOG_WARNING_MESSAGE("rrdtool exited with status: " +
                       boost::lexical_cast<std::string>(exitStatus));
}


} // namespace rrd
} // namespace monitor

