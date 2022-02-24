/*
 * RRDTool.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <monitor/rrd/RRDTool.hpp>

#include <boost/bind/bind.hpp>
#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/string/join.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <shared_core/SafeConvert.hpp>

#include <core/system/Process.hpp>
#include <core/system/ShellUtils.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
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
         long userMs = safe_convert::stringTo<long>(match[1], 0) * 1000;
         response.userTime = boost::posix_time::milliseconds(userMs);
         long sysMs = safe_convert::stringTo<long>(match[2], 0) * 1000;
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

std::string rrdType(const std::string& metricType)
{
   if (boost::algorithm::iequals(metricType, "gauge"))
      return "GAUGE";
   else if (boost::algorithm::iequals(metricType, "counter"))
      return "COUNTER";
   else
      return "GAUGE";
}

std::string dsArg(const std::string& name,
                  const std::string& metricType,
                  int heartbeat)
{
   std::string type = rrdType(metricType);

   // Set the maximum for COUNTER metrics to a quadrillion (10^15, "peta").
   // This allows us to reset the counter and not have it register as an
   // integer overflow. http://oss.oetiker.ch/rrdtool/doc/rrdcreate.en.html
   std::string max = type == std::string("COUNTER") ? "1000000000000000" : "U";

   boost::format fmt("DS:%1%:%2%:%3%:U:%4%");
   std::string arg = boost::str(fmt % name
                                    % type
                                    % heartbeat
                                    % max);
   return arg;
}

std::string rraArg(const std::string& consolidationFunc, int steps, int rows)
{
   boost::format rraFmt("RRA:%1%:0.5:%2%:%3%");
   std::string arg = boost::str(rraFmt % consolidationFunc
                                       % steps
                                       % rows);
   return arg;
}


void handleCommandResponse(const CommandResponse& response)
{
   if (!response)
   {
      // screen out update granularity errors
      if (boost::algorithm::contains(response.error, "minimum one second step"))
         return;

      std::ostringstream ostr;
      ostr << "Error executing RRD command: [" << response.command << "] "
           << "(" << response.error << ")";
      LOG_ERROR_MESSAGE(ostr.str());
   }
}

} // anonymous namespace
   

std::ostream& operator << (std::ostream& ostr, const Command& command)
{
   ostr << command.name << " " << boost::algorithm::join(command.args, " ");
   return ostr;
}

Error RRDTool::initialize()
{
   // form command to rrdtool (tell it to wait for commands on stdin)
   shell_utils::ShellCommand rrdtoolCmd(rrdtoolBinary_);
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
   Error error = processSupervisor_.runCommand(rrdtoolCmd, options, cb);
   if (error)
      return error;

   // change to rrd path
   submitCommand(Command("cd", rrdRootPath_.getAbsolutePath()),
                 handleCommandResponse);

   return Success();
}

void RRDTool::submitMetric(const metrics::Metric& metric)
{
   doSubmitMetric(metric);
}

void RRDTool::submitMultiMetric(const metrics::MultiMetric& metric)
{
   doSubmitMetric(metric);
}

void RRDTool::createRRDFile(const core::FilePath& rrdPath,
                            const metrics::MetricBase& metric,
                            const std::vector<std::string>& dsArgs)
{
   // remove the file if it already exists
   Error error = rrdPath.removeIfExists();
   if (error)
      LOG_ERROR(error);

   // build args to create call
   std::vector<std::string> args;

   // filename
   args.push_back(rrdPath.getFilename());

   // specify interval
   args.push_back("--step");

   args.push_back(safe_convert::numberToString(step_));

   // build data source definition
   std::copy(dsArgs.begin(), dsArgs.end(), std::back_inserter(args));

   // setup RRAs
   args.push_back(rraArg("AVERAGE", 1, archiveOneMinute_));

   // archive five minute
   int stepsPer5Min = 300 / step_;
   args.push_back(rraArg("AVERAGE", stepsPer5Min, archiveFiveMinute_));
   args.push_back(rraArg("MIN", stepsPer5Min, archiveFiveMinute_));
   args.push_back(rraArg("MAX", stepsPer5Min, archiveFiveMinute_));

   // archive hourly metrics
   int stepsPerHour = 3600 / step_;
   args.push_back(rraArg("AVERAGE", stepsPerHour, archiveHourly_));
   args.push_back(rraArg("MIN", stepsPerHour, archiveHourly_));
   args.push_back(rraArg("MAX", stepsPerHour, archiveHourly_));

   // archive daily metrics
   int stepsPerDay = stepsPerHour * 24;
   args.push_back(rraArg("AVERAGE", stepsPerDay, archiveDaily_));
   args.push_back(rraArg("MIN", stepsPerDay, archiveDaily_));
   args.push_back(rraArg("MAX", stepsPerDay, archiveDaily_));

   // submit command
   submitCommand(Command("create", args), handleCommandResponse);
}

void RRDTool::updateRRDFile(const core::FilePath& rrdPath,
                            const metrics::MetricBase& metric,
                            const std::vector<double>& values)
{
   // build args to update call
   std::vector<std::string> args;

   // filename
   args.push_back(rrdPath.getFilename());

   // args (timestamp and value)
   std::ostringstream ostr;
   int ts = date_time::secondsSinceEpoch(metric.timestamp());
   ostr << std::fixed << ts;
   ostr.unsetf(std::ios_base::floatfield);
   if (rrdType(metric.type()) == std::string("COUNTER"))
   {
      // counters should have no decimal places
      ostr.precision(0);
   }
   ostr << std::fixed;
   BOOST_FOREACH(double value, values)
   {
      ostr << ":" << value;
   }
   args.push_back(ostr.str());

   // submit command
   submitCommand(Command("update", args), handleCommandResponse);
}



FilePath RRDTool::rrdPathForMetric(const metrics::Metric& metric)
{
   boost::format fmt("%1%.%2%.rrd");
   std::string dbFile = boost::str(fmt % metric.scope()
                                       % metric.data().name);

   return rrdRootPath_.completeChildPath(dbFile);
}


void RRDTool::createRRDFileForMetric(const FilePath& rrdPath,
                                     const metrics::Metric& metric)
{
   // build ds args to create call
   std::vector<std::string> dsArgs;
   dsArgs.push_back(dsArg(metric.data().name,
                          metric.type(),
                          heartbeat_));

   createRRDFile(rrdPath, metric, dsArgs);
}

void RRDTool::updateRRDFile(const FilePath& rrdPath,
                            const metrics::Metric& metric)
{
   // build value list
   std::vector<double> values;
   values.push_back(metric.data().value);

   // update
   updateRRDFile(rrdPath, metric, values);
}

FilePath RRDTool::rrdPathForMetric(const metrics::MultiMetric& metric)
{
   boost::format fmt("%1%.rrd");
   std::string dbFile = boost::str(fmt % metric.scope());
   return rrdRootPath_.completeChildPath(dbFile);
}

void RRDTool::createRRDFileForMetric(const FilePath& rrdPath,
                                     const metrics::MultiMetric& metric)
{
   // build ds args to create call
   std::vector<std::string> dsArgs;
   BOOST_FOREACH(const metrics::MetricData& data, metric.data())
   {
      dsArgs.push_back(dsArg(data.name,
                       metric.type(),
                       heartbeat_));
   }

   createRRDFile(rrdPath, metric, dsArgs);
}

void RRDTool::updateRRDFile(const FilePath& rrdPath,
                            const metrics::MultiMetric& metric)
{
   // build value list
   std::vector<double> values;
   BOOST_FOREACH(const metrics::MetricData& data, metric.data())
   {
      values.push_back(data.value);
   }

   // update
   updateRRDFile(rrdPath, metric, values);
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
} // namespace rstudio

