/*
 * Collector.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <monitor/metrics/Collector.hpp>

#include <stdlib.h>
#include <unistd.h>

#include <sys/sysinfo.h>

#include <cmath>
#include <numeric>

#include <boost/foreach.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Log.hpp>
#include <core/BoostThread.hpp>
#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

#include <core/system/PosixUser.hpp>

#include <monitor/metrics/ProcessInfo.hpp>

/*
using namespace core::safe_convert;
util.cpuPercent = stringTo<double>(fields[0], 0);
util.memoryPercent = stringTo<double>(fields[1], 0);
util.totalMemory = stringTo<double>(fields[2], 0);
util.activeSessions = stringTo<int>(fields[3], 0);
util.loadAverage = stringTo<double>(fields[4], 0);
util.numCpus = stringTo<int>(fields[5],0);
util.swapPercent = stringTo<double>(fields[6], 0);
*/

using namespace core;

namespace monitor {
namespace metrics {

namespace {

void extractMeminfo(const std::string& line,
                    const std::string& name,
                    __kernel_ulong_t* pValue)
{
   if (boost::algorithm::starts_with(line, name + ":"))
   {
      std::vector<std::string> vals;
      boost::algorithm::split(vals,
                              line,
                              boost::is_any_of(" "),
                              boost::algorithm::token_compress_on);
      if (vals.size() > 1)
         *pValue = safe_convert::stringTo<__kernel_ulong_t>(vals[1], 0) * 1024L;
   }

}


} // anonymous namespace

const int kCpuUser = 0;
const int kCpuNice = 1;
const int kCpuSystem = 2;
const int kCpuIdle = 3;
const int kCpuIowait = 4;
const int kCpuIrq = 5;
const int kCpuSoftirq = 6;

Error systemCpuData(std::vector<double>* pData)
{
   // get clock ticks (bail if we can't)
   double clockTicks = ::sysconf(_SC_CLK_TCK);
   if (clockTicks == -1)
   {
      Error error = systemError(errno, ERROR_LOCATION);
      return error;
   }

   // read the cpu times (first line of /proc/stat)
   // 'user nice system idle iowait irq softirq'
   std::string cpuTimes;
   Error error = core::readStringFromFile(FilePath("/proc/stat"),
                                          &cpuTimes,
                                          string_utils::LineEndingPassthrough,
                                          1,
                                          2);
   if (error)
      return error;

   // split into strings
   std::vector<std::string> strTimes;
   boost::algorithm::split(strTimes,
                           cpuTimes,
                           boost::is_any_of(" "),
                           boost::algorithm::token_compress_on);
   const int kCpuFields = 7;
   if (strTimes.size() < (kCpuFields + 1))
   {
      Error error = systemError(boost::system::errc::protocol_error,
                                ERROR_LOCATION);
      error.addProperty("cpu-times", cpuTimes);
      return error;
   }

   // convert to double (exclude first field, it's text)
   pData->clear();
   for(std::size_t i = 1; i<= kCpuFields; i++)
   {
      pData->push_back(safe_convert::stringTo<double>(strTimes[i], 0) /
                       clockTicks);
   }

   // success
   return Success();
}

Error systemMemoryData(SystemMemoryData* pData)
{
   // read sys memory via sysinfo
   struct sysinfo info;
   if (::sysinfo(&info) == 0)
   {
      // system memory
      __kernel_ulong_t total = info.totalram * info.mem_unit;
      __kernel_ulong_t free = info.freeram * info.mem_unit;
      __kernel_ulong_t bufferram = info.bufferram * info.mem_unit;
      __kernel_ulong_t cached = 0;
      __kernel_ulong_t active = 0;
      __kernel_ulong_t inactive = 0;
      std::vector<std::string> lines;
      Error error = core::readStringVectorFromFile(FilePath("/proc/meminfo"),
                                                   &lines);
      if (!error)
      {
         BOOST_FOREACH(const std::string& line, lines)
         {
            extractMeminfo(line, "Cached", &cached);
            extractMeminfo(line, "Active", &active);
            extractMeminfo(line, "Inactive", &inactive);
         }

         pData->total = total;
         pData->available = free + bufferram + cached;;
         pData->used = pData->total - pData->available;
         if (pData->total > 0)
            pData->percent = (pData->used / pData->total) * 100;
      }
      else
      {
         LOG_ERROR(error);
      }

      // swap memory
      __kernel_ulong_t totalswap = info.totalswap * info.mem_unit;
      __kernel_ulong_t freeswap = info.freeswap * info.mem_unit;
      pData->swapTotal = totalswap;
      pData->swapAvailable = freeswap;
      pData->swapUsed = pData->swapTotal - pData->swapAvailable;
      if (pData->swapTotal > 0)
         pData->swapPercent = (pData->swapUsed / pData->swapTotal) * 100;
   }

   return Success();
}

void collectSystemMetrics(const MultiMetricHandler& multiMetricHandler)
{
   // system load average
   double loadavg[3];
   if (::getloadavg(loadavg, 3) != -1)
   {
      std::vector<MetricData> data;
      data.push_back(MetricData("1min", loadavg[0]));
      data.push_back(MetricData("5min", loadavg[1]));
      data.push_back(MetricData("15min", loadavg[2]));
      MultiMetric loadMetric("system.load", data);
      multiMetricHandler(loadMetric);
   }
   else
   {
      Error error = systemError(errno, ERROR_LOCATION);
      LOG_ERROR(error);
   }

   // read the cpu times twice (sleep 100ms in between)
   std::vector<double> t1, t2;
   Error error1 = systemCpuData(&t1);
   boost::this_thread::sleep(boost::posix_time::milliseconds(100));
   Error error2 = systemCpuData(&t2);
   if (!error1 && !error2)
   {
      // compute the percentages
      std::vector<double> percentages;
      double allDelta = std::accumulate(t2.begin(), t2.end(), 0.0) -
                        std::accumulate(t1.begin(), t1.end(), 0.0);

      for(std::size_t i = 0; i<t1.size(); i++)
      {
         double delta = t2[i] - t1[i];
         if (allDelta > 0)
         {
            double percentage = (100 * delta) / allDelta;
            percentage = round(percentage * 100) / 100;
            percentages.push_back(percentage);
         }
         else
         {
            percentages.push_back(0);
         }
      }

      // report as metrics
      // user nice system idle iowait irq softirq
      std::vector<MetricData> data;
      data.push_back(MetricData("user", percentages[kCpuUser]));
      data.push_back(MetricData("nice", percentages[kCpuNice]));
      data.push_back(MetricData("system", percentages[kCpuSystem]));
      data.push_back(MetricData("idle", percentages[kCpuIdle]));
      data.push_back(MetricData("iowait", percentages[kCpuIowait]));
      data.push_back(MetricData("irq", percentages[kCpuIrq]));
      data.push_back(MetricData("softirq", percentages[kCpuSoftirq]));
      MultiMetric cpuMetric("system.cpu", data, "gauge", "percent");
      multiMetricHandler(cpuMetric);
   }
   else
   {
      if (error1)
         LOG_ERROR(error1);
      if (error2)
         LOG_ERROR(error1);
   }

   // memory data
   SystemMemoryData memData;
   Error error = systemMemoryData(&memData);
   if (error)
      LOG_ERROR(error);

   std::vector<MetricData> data;
   data.push_back(MetricData("total", memData.total));
   data.push_back(MetricData("available", memData.available));
   data.push_back(MetricData("used", memData.used));
   MultiMetric sysmemMetric("system.memory", data, "gauge", "Bytes");
   multiMetricHandler(sysmemMetric);

   data.clear();
   data.push_back(MetricData("total", memData.swapTotal));
   data.push_back(MetricData("available", memData.swapAvailable));
   data.push_back(MetricData("used", memData.swapUsed));
   MultiMetric swapmemMetric("system.swap", data, "gauge", "Bytes");
   multiMetricHandler(swapmemMetric);
}

void collectRSessionMetrics(const MetricHandler& metricHandler,
                            const MultiMetricHandler& multiMetricHandler)
{
   // enumerate rsession processes
   std::vector<ProcessInfo> processes = getProcesses("rsession");

   // report number of sessions
   Metric sessionsMetric("rsessions",
                         MetricData("count", processes.size()));
   metricHandler(sessionsMetric);

   // report metrics for each process
   BOOST_FOREACH(const ProcessInfo& proc, processes)
   {
      // first get the username
      std::string username;
      Error error = proc.username(&username);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      // get the cpu percent and log it
      double cpuPercent;
      error = proc.cpuPercent(boost::posix_time::milliseconds(100),
                              &cpuPercent);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }
      Metric cpuMetric("rsession." + username + ".cpu",
                       MetricData("usage", cpuPercent),
                       "gauge",
                       "percent");
      metricHandler(cpuMetric);

      // get the memory usage and log it
      MemoryInfo memInfo;
      error = proc.memoryInfo(&memInfo);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }
      std::vector<MetricData> memData;
      memData.push_back(MetricData("rss", memInfo.rss));
      memData.push_back(MetricData("vms", memInfo.vms));
      MultiMetric memMetric("rsession." + username + ".memory",
                            memData,
                            "gauge",
                            "Bytes");
      multiMetricHandler(memMetric);
   }
}

} // namespace metrics
} // namespace monitor


