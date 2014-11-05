/*
 * Collector.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <stdlib.h>
#include <unistd.h>

#ifndef __APPLE__
#include <sys/sysinfo.h>
#endif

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

#include <monitor/metrics/Collector.hpp>

/*
system.load - 2014-Nov-05 17:26:33
   1min=0.18
   5min=0.17
   15min=0.2
system.cpu (percent) - 2014-Nov-05 17:26:33
   user=0
   nice=0
   system=0
   idle=100
   iowait=0
   irq=0
   softirq=0
system.memory (Bytes) - 2014-Nov-05 17:26:34
   total=6.25189e+09
   available=4.66374e+09
   used=1.58815e+09
system.swap (Bytes) - 2014-Nov-05 17:26:34
   total=6.4393e+09
   available=6.4393e+09
   used=0


rsession.jjallaire.cpu::usage 0percent - 2014-Nov-05 17:26:34
rsessions::count 1 - 2014-Nov-05 17:26:34
rsession.jjallaire.memory (Bytes) - 2014-Nov-05 17:26:34
   rss=7.70048e+07
   vms=4.75886e+08

*/

using namespace core;

namespace monitor {
namespace metrics {

namespace {

const int kCpuFields = 7;

Error readCpuData(std::vector<double>* pData)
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

SystemUtilization getSystemUtilization()
{
   return SystemUtilization();
}

void collectSystemMetrics(const MetricHandler& metricHandler,
                          const MultiMetricHandler& multiMetricHandler)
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

#ifndef __APPLE__
   // read the cpu times twice (sleep 100ms in between)
   std::vector<double> t1, t2;
   Error error1 = readCpuData(&t1);
   boost::this_thread::sleep(boost::posix_time::milliseconds(100));
   Error error2 = readCpuData(&t2);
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
      data.push_back(MetricData("user", percentages[0]));
      data.push_back(MetricData("nice", percentages[1]));
      data.push_back(MetricData("system", percentages[2]));
      data.push_back(MetricData("idle", percentages[3]));
      data.push_back(MetricData("iowait", percentages[4]));
      data.push_back(MetricData("irq", percentages[5]));
      data.push_back(MetricData("softirq", percentages[6]));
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

         // compute multi-metric
         double avail = free + bufferram + cached;
         double used = total - avail;

         std::vector<MetricData> data;
         data.push_back(MetricData("total", total));
         data.push_back(MetricData("available", avail));
         data.push_back(MetricData("used", used));
         MultiMetric sysmemMetric("system.memory2", data, "gauge", "Bytes");
         multiMetricHandler(sysmemMetric);
      }
      else
      {
         LOG_ERROR(error);
      }

      // swap memory
      __kernel_ulong_t totalswap = info.totalswap * info.mem_unit;
      __kernel_ulong_t freeswap = info.freeswap * info.mem_unit;
      double used = totalswap - freeswap;
      std::vector<MetricData> data;
      data.push_back(MetricData("total", totalswap));
      data.push_back(MetricData("available", freeswap));
      data.push_back(MetricData("used", used));
      MultiMetric swapmemMetric("system.swap2", data, "gauge", "Bytes");
      multiMetricHandler(swapmemMetric);
   }


#endif

}

void collectRSessionMetrics(const MetricHandler& metricHandler,
                            const MultiMetricHandler& multiMetricHandler)
{

}

} // namespace metrics
} // namespace monitor


