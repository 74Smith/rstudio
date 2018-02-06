/*
 * ProcessInfo.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <monitor/metrics/ProcessInfo.hpp>

#include <sys/sysinfo.h>

#include <numeric>

#include <boost/foreach.hpp>
#include <boost/format.hpp>

#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/replace.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Error.hpp>
#include <core/DateTime.hpp>
#include <core/BoostThread.hpp>
#include <core/FileSerializer.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/PosixUser.hpp>

#include <monitor/metrics/Collector.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace monitor {
namespace metrics {

namespace {

bool isNumber(const std::string& str)
{
   if (str.empty())
      return false;

   BOOST_FOREACH(char ch, str)
   {
      if (!std::isdigit(ch))
         return false;
   }

   return true;
}

Error readStatFields(const FilePath& statFilePath,
                     std::size_t numRequiredFields,
                     std::vector<std::string>* pFields)
{
   if (!statFilePath.exists())
      return core::fileNotFoundError(statFilePath, ERROR_LOCATION);

   std::string str;
   Error error = core::readStringFromFile(statFilePath, &str);
   if (error)
      return error;

   boost::algorithm::split(*pFields, str,
                           boost::is_any_of(" "),
                           boost::algorithm::token_compress_on);
   if (pFields->size() < numRequiredFields)
   {
      Error error = systemError(boost::system::errc::protocol_error,
                                ERROR_LOCATION);
      error.addProperty("stat-fields", str);
      return error;
   }

   return Success();
}

Error readArguments(const FilePath& cmdlineFilePath, std::vector<std::string> *pOutArguments)
{
   if (!cmdlineFilePath.exists())
      return core::fileNotFoundError(cmdlineFilePath, ERROR_LOCATION);

   std::string cmdlineStr;
   Error error = core::readStringFromFile(cmdlineFilePath, &cmdlineStr);
   if (error)
      return error;

   // split the arguments in a vector, delimited by the null terminator
   boost::split(*pOutArguments, cmdlineStr, boost::is_from_range(0, 0));

   // remove the actual program from the arguments
   // specified at the first vector element
   pOutArguments->erase(pOutArguments->begin());

   return Success();
}

} // anonymous namespace

ProcessInfo::ProcessInfo(PidType pid)
   : pid_(pid)
{
   boost::format fmt("/proc/%1%");
   std::string dir = boost::str(fmt % pid);
   procDir_ = FilePath(dir);

   std::vector<std::string> fields;
   Error error = readStatFields(procDir_.childPath("stat"), 13, &fields);
   if (error)
   {
      logErrorIfNecessary(error, ERROR_LOCATION);
      return;
   }

   // get name (strip parens)
   std::string name = fields[1];
   boost::algorithm::replace_all(name, "(", "");
   boost::algorithm::replace_all(name, ")", "");
   name_ = name;

   // get state
   state_ = fields[2];

   // get parent process id
   std::string ppidStr = fields[3];
   ppid_ = safe_convert::stringTo<PidType>(ppidStr, 0);

   //get process arguments
   error = readArguments(procDir_.childPath("cmdline"), &arguments_);
   if (error)
   {
      logErrorIfNecessary(error, ERROR_LOCATION);
      return;
   }
}

Error ProcessInfo::userIds(UserIds* pUserIds) const
{
   FilePath statusFilePath = procDir_.childPath("status");
   std::vector<std::string> lines;
   Error error = core::readStringVectorFromFile(statusFilePath, &lines);
   if (error)
      return error;

   BOOST_FOREACH(const std::string& line, lines)
   {
      if (boost::algorithm::starts_with(line, "Uid:"))
      {
         std::vector<std::string> fields;
         boost::algorithm::split(fields,
                                 line,
                                 boost::algorithm::is_any_of(" \t"),
                                 boost::algorithm::token_compress_on);
         if (fields.size() >= 4)
         {
            pUserIds->real = safe_convert::stringTo<uid_t>(fields[1], 0);
            pUserIds->effective = safe_convert::stringTo<uid_t>(fields[2], 0);
            pUserIds->saved = safe_convert::stringTo<uid_t>(fields[3], 0);
            return Success();
         }
      }
   }

   // didn't find the line, return error
   return systemError(boost::system::errc::protocol_error,
                      "Unable to find Uid field in /proc/<pid>/status",
                      ERROR_LOCATION);

}

Error ProcessInfo::username(std::string* pUsername) const
{
   UserIds ids;
   Error error = userIds(&ids);
   if (error)
      return error;

   core::system::user::User user;
   error = core::system::user::userFromId(ids.effective, &user);
   if (error)
      return error;

   *pUsername = user.username;
   return Success();
}


Error ProcessInfo::cpuTimes(CpuTimes* pCpuTimes) const
{
   // get clock ticks (bail if we can't)
   double clockTicks = ::sysconf(_SC_CLK_TCK);
   if (clockTicks == -1)
      return systemError(errno, ERROR_LOCATION);

   // read fields
   std::vector<std::string> fields;
   Error error = readStatFields(procDir_.childPath("stat"), 15, &fields);
   if (error)
      return error;

   double cpuUser = safe_convert::stringTo<double>(fields[13], 0);
   cpuUser = cpuUser / clockTicks;
   double cpuSystem = safe_convert::stringTo<double>(fields[14], 0);
   cpuSystem = cpuSystem / clockTicks;

   pCpuTimes->user = cpuUser;
   pCpuTimes->system = cpuSystem;

   return Success();
}

Error ProcessInfo::cpuPercent(boost::posix_time::time_duration interval,
                              double* pCpuPercent) const
{
   // sample system and user times at 100ms interval
   std::vector<double> sys1, sys2;
   CpuTimes proc1, proc2;
   Error error = systemCpuData(&sys1);
   if (error)
      return error;
   double sysTotal1 = std::accumulate(sys1.begin(), sys1.end(), 0.0);
   error = cpuTimes(&proc1);
   if (error)
      return error;
   boost::this_thread::sleep(interval);
   error = systemCpuData(&sys2);
   if (error)
      return error;
   double sysTotal2 = std::accumulate(sys2.begin(), sys2.end(), 0.0);
   error = cpuTimes(&proc2);
   if (error)
      return error;

   double deltaProc = (proc2.user - proc1.user) + (proc2.system - proc1.system);
   double deltaTime = sysTotal2 - sysTotal1;

   if (deltaTime > 0)
   {
      *pCpuPercent = (deltaProc / deltaTime) * 100;
   }
   else
   {
      *pCpuPercent = 0;
   }

   return Success();
}


Error ProcessInfo::memoryInfo(MemoryInfo* pMemoryInfo) const
{
   // get the page size
   double pageSize = ::sysconf(_SC_PAGESIZE);
   if (pageSize == -1)
      return systemError(errno, ERROR_LOCATION);

   // read the memory fields
   std::vector<std::string> fields;
   Error error = readStatFields(procDir_.childPath("statm"), 2, &fields);
   if (error)
      return error;

   // convert to required units and return
   double vms = safe_convert::stringTo<double>(fields[0], 0);
   pMemoryInfo->vms = vms * pageSize;
   double rss = safe_convert::stringTo<double>(fields[1], 0);
   pMemoryInfo->rss = rss * pageSize;

   return Success();
}

Error ProcessInfo::memoryPercent(double *pMemoryPercent) const
{
   // get total system memory
   struct sysinfo info;
   if (::sysinfo(&info) != 0)
      return systemError(errno, ERROR_LOCATION);
   unsigned long total = info.totalram * info.mem_unit;
   if (total == 0) // protect against divide by zero
   {
      *pMemoryPercent = 0;
      return Success();
   }

   // get processs resident set size
   MemoryInfo memInfo;
   Error error = memoryInfo(&memInfo);
   if (error)
      return error;

   // calculate memory percent then return
   *pMemoryPercent = (memInfo.rss / total) * 100;
   return Success();
}

Error ProcessInfo::creationTime(boost::posix_time::ptime* pCreationTime) const
{
   // get clock ticks (bail if we can't)
   double clockTicks = ::sysconf(_SC_CLK_TCK);
   if (clockTicks == -1)
      return systemError(errno, ERROR_LOCATION);

   // get boot time
   double bootTime = 0.0;
   std::vector<std::string> lines;
   Error error = core::readStringVectorFromFile(FilePath("/proc/stat"), &lines);
   if (error)
      return error;
   BOOST_FOREACH(const std::string& line, lines)
   {
      if (boost::algorithm::starts_with(line, "btime"))
      {
         std::vector<std::string> fields;
         boost::algorithm::split(fields,
                                 line,
                                 boost::algorithm::is_any_of(" \t"),
                                 boost::algorithm::token_compress_on);
         if (fields.size() > 1)
         {
            bootTime = safe_convert::stringTo<double>(fields[1], 0);
            break;
         }
      }
   }
   if (bootTime == 0.0)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Unable to find btime in /proc/stat",
                         ERROR_LOCATION);
   }


   // read the stat fields
   std::vector<std::string> fields;
   error = readStatFields(procDir_.childPath("stat"), 22, &fields);
   if (error)
      return error;

   // get the creation time and return success
   double startTicks = safe_convert::stringTo<double>(fields[21], 0);
   double startSecs = (startTicks / clockTicks) + bootTime;
   *pCreationTime = date_time::timeFromSecondsSinceEpoch(startSecs);
   return Success();

}

void ProcessInfo::logErrorIfNecessary(const Error& error,
                                      const ErrorLocation& location)
{
   if (!core::isPathNotFoundError(error))
      core::log::logError(error, location);
}

std::vector<ProcessInfo> getProcessesByFilter(ProcessFilter filter)
{
   // processes to return
   std::vector<ProcessInfo> procs;

   // get all of the children of the /proc directory
   std::vector<FilePath> procDirs;
   Error error = FilePath("/proc").children(&procDirs);
   if (error)
   {
      LOG_ERROR(error);
      return procs;
   }

   // enumerate them
   BOOST_FOREACH(const FilePath& procDir, procDirs)
   {
      if (isNumber(procDir.filename()))
      {
         PidType pid = safe_convert::stringTo<PidType>(procDir.filename(), 0);
         ProcessInfo procInfo(pid);
         if (!procInfo.empty())
         {
            if (filter(procInfo))
                procs.push_back(procInfo);
         }
      }
   }

   return procs;
}

namespace {

bool namedProcessFilter(const ProcessInfo& procInfo, const std::string& named)
{
   return named.empty() || (named == procInfo.name());
}

bool pidListProcessFilter(const ProcessInfo& procInfo,
                          const std::vector<PidType>& pids)
{
   return std::find(pids.begin(), pids.end(), procInfo.pid()) != pids.end();
}


} // anonymous namespace


std::vector<ProcessInfo> getProcesses(const std::string& named)
{
   return getProcessesByFilter(boost::bind(namedProcessFilter, _1, named));
}

std::vector<ProcessInfo> getProcesses(const std::vector<PidType>& pids)
{
   return getProcessesByFilter(boost::bind(pidListProcessFilter, _1, pids));
}

ProcessesByUser getProcessesByUser(const std::string& named)
{
   ProcessesByUser processesByUser;
   std::vector<ProcessInfo> processes = getProcesses(named);
   BOOST_FOREACH(const ProcessInfo& process, processes)
   {
      std::string username;
      Error error = process.username(&username);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      processesByUser[username].push_back(process);
   }

   return processesByUser;
}

bool getProcessArgument(const std::vector<std::string>& args,
                        const std::string& whichArg,
                        std::string *pOutValue)
{
   if (args.empty() || whichArg.empty() || !pOutValue)
      return false;

   for (size_t i = 0; i < args.size(); ++i)
   {
      if (args.at(i) == whichArg)
      {
         // the value that we seek should be in the next array element
         if (i + 1 < args.size())
         {
            *pOutValue = args.at(i+1);
            return true;
         }
      }
   }

   return false;
}

} // namespace metrics
} // namespace monitor
} // namespace rstudio

