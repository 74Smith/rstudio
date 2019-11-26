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
#include <core/Thread.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

#include <core/system/PosixUser.hpp>

#include <monitor/metrics/ProcessInfo.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace monitor {
namespace metrics {

namespace {

void extractMeminfo(const std::string& line,
                    const std::string& name,
                    unsigned long * pValue)
{
   if (boost::algorithm::starts_with(line, name + ":"))
   {
      std::vector<std::string> vals;
      boost::algorithm::split(vals,
                              line,
                              boost::is_any_of(" "),
                              boost::algorithm::token_compress_on);
      if (vals.size() > 1)
         *pValue = safe_convert::stringTo<unsigned long>(vals[1], 0) * 1024L;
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
   for(int i = 1; i<= kCpuFields; i++)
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
      unsigned long total = info.totalram * info.mem_unit;
      unsigned long free = info.freeram * info.mem_unit;
      unsigned long bufferram = info.bufferram * info.mem_unit;
      unsigned long cached = 0;
      unsigned long active = 0;
      unsigned long inactive = 0;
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
      unsigned long totalswap = info.totalswap * info.mem_unit;
      unsigned long freeswap = info.freeswap * info.mem_unit;
      pData->swapTotal = totalswap;
      pData->swapAvailable = freeswap;
      pData->swapUsed = pData->swapTotal - pData->swapAvailable;
      if (pData->swapTotal > 0)
         pData->swapPercent = (pData->swapUsed / pData->swapTotal) * 100;
   }

   // now read memory info via cgroups and override if applicable
   std::string data;
   Error error = core::readStringFromFile(FilePath("/sys/fs/cgroup/memory/memory.limit_in_bytes"), &data);
   if (!error)
   {
      boost::replace_last(data, "\n", "");
      uint64_t limitInBytes = safe_convert::stringTo<uint64_t>(data, 0);
      if (limitInBytes > pData->total)
      {
         // since the cgroup memory limit is greater than the actual system value
         // that means the cgroup can use all of the host memory (if running in a container)
         // or we are not running in a container at all - simply return the values we already fethed
         return Success();
      }
      pData->total = limitInBytes;

      error = core::readStringFromFile(FilePath("/sys/fs/cgroup/memory/memory.usage_in_bytes"), &data);
      if (!error)
      {
         boost::replace_last(data, "\n", "");
         uint64_t usageInBytes = safe_convert::stringTo<uint64_t>(data, 0);
         pData->used = usageInBytes;

         pData->available = pData->total - pData->used;
         if (pData->total > 0)
            pData->percent = (pData->used / pData->total) * 100.0;
         else
            pData->percent = 0.0;
      }
      else
      {
         LOG_ERROR(error);
      }
   }
   else
   {
      LOG_ERROR(error);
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
      MultiMetric cpuMetric("system.cpu.usage", data, "gauge", "percent");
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

void collectRSessionMetrics(boost::asio::io_service& ioService,
                            const MetricHandler& metricHandler,
                            const MultiMetricHandler& multiMetricHandler)
{
   // get processes by user - this is done on a separate thread because
   // walking the entire process tree for the system can potentially
   // be extremely expensive
   //
   // if we perform this on the main thread we will stall all incoming requests,
   // which can be disastrous because the session process blocks until calls to
   // log_console_action return a response
   core::thread::safeLaunchThread([&ioService, metricHandler, multiMetricHandler]()
   {
      ProcessesByUser processesByUser = getProcessesByUser("rsession");

      size_t totalSessions = 0;
      BOOST_FOREACH(const ProcessesByUser::value_type& pair, processesByUser)
      {
         // get processes for user
         std::string username = pair.first;
         const std::vector<ProcessInfo>& processes = pair.second;

         // increment total sessions
         totalSessions += processes.size();

         // aggregate user data accross sessions
         size_t userSessions = processes.size();
         double userCpuPercent = 0;
         MemoryInfo userMemInfo;
         BOOST_FOREACH(const ProcessInfo& proc, processes)
         {
            // get the cpu percent
            double cpuPercent;
            Error error = proc.cpuPercent(boost::posix_time::milliseconds(100),
                                          &cpuPercent);
            if (error)
            {
               ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
               continue;
            }
            userCpuPercent += cpuPercent;

            // get the memory usage
            MemoryInfo memInfo;
            error = proc.memoryInfo(&memInfo);
            if (error)
            {
               ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
               continue;
            }
            userMemInfo.rss += memInfo.rss;
            userMemInfo.vms += memInfo.vms;
         }

         // report user sessions
         Metric sessionsMetric("rsession." + username + ".sessions",
                               MetricData("count", userSessions));
         metricHandler(sessionsMetric);

         // report cpu usage for user
         Metric cpuMetric("rsession." + username + ".cpu",
                          MetricData("usage", userCpuPercent),
                          "gauge",
                          "percent");
         metricHandler(cpuMetric);

         // report memory usage for user
         std::vector<MetricData> memData;
         memData.push_back(MetricData("rss", userMemInfo.rss));
         memData.push_back(MetricData("vms", userMemInfo.vms));
         MultiMetric memMetric("rsession." + username + ".memory",
                               memData,
                               "gauge",
                               "Bytes");

         // handle the metric on the main thread - we do this because
         // metric writing is NOT thread-safe
         ioService.post([=](){ multiMetricHandler(memMetric); });
      }

      // report total number of sessions
      Metric sessionsMetric("rsessions",
                            MetricData("count", totalSessions));

      // handle the metric on the main thread - we do this because
      // metric writing is NOT thread-safe
      ioService.post([=](){ metricHandler(sessionsMetric); });
   });
}

} // namespace metrics
} // namespace monitor
} // namespace rstudio


