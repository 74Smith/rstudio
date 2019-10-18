/*
 * ResourceUtilization.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#include "ResourceUtilization.hpp"

#include <boost/algorithm/string.hpp>

#include <shared_core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/FileMode.hpp>
#include <core/system/PosixSystem.hpp>

#define VIRTUAL_MEMORY  0
#define PHYSICAL_MEMORY 1

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;

ResourceUtilization::ResourceUtilization(pid_t pid) : pid_(pid)
{
   clockTicksPerSecond_ = sysconf(_SC_CLK_TCK);
   bytesPerPage_ = sysconf(_SC_PAGESIZE);
}

Error ResourceUtilization::init()
{
   Error error = getSystemTicks(&lastSystemTicks_);
   if (error)
      return error;

   error = getProcessTicks(&lastProcTicks_);
   if (error)
      return error;

   return Success();
}

template<typename... Args>
Error ResourceUtilization::readStatFields(const FilePath& statFile, unsigned int index,
                                          std::string* pStore, Args... args)
{
   Error error = readStatFields(statFile, index, pStore);
   if (error)
      return error;

   error = readStatFields(statFile, args...);
   if (error)
      return error;

   return Success();
}

Error ResourceUtilization::readStatFields(const FilePath& statFile, unsigned int index, std::string* pStore)
{
   // check to see if we can read from the file
   if (!statFile.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Cannot read stat file: " + statFile.getAbsolutePath(), ERROR_LOCATION);
   }

   bool readable = false;
   Error error = core::system::isFileReadable(statFile, &readable);
   if (error)
      return error;

   if (!readable)
   {
       return systemError(boost::system::errc::permission_denied,
                          "Insufficient permission to read /proc/stat", ERROR_LOCATION);
   }

   // read the contents of the file
   std::string contents;
   error = core::readStringFromFile(statFile, &contents);
   if (error)
      return error;

   std::vector<std::string> statOutput;
   boost::algorithm::split(statOutput, contents, boost::is_any_of(" "));

   // remove any empty strings in the output (these can occur due to formatting, which we want to ignore)
   for (auto iter = statOutput.begin(); iter != statOutput.end();)
   {
      if (string_utils::trimWhitespace(*iter) == "")
      {
         iter = statOutput.erase(iter);
         continue;
      }

      ++iter;
   }

   // check to make sure the stat output is long enough for the requested index
   if (statOutput.size() <= index)
   {
      return systemError(boost::system::errc::invalid_seek,
                         "stat output was too short", ERROR_LOCATION);
   }

   // store the result
   *pStore = statOutput[index];

   return Success();
}

Error ResourceUtilization::getSystemTicks(clock_t *pTicks)
{
   // we do not actually use the result of filled-in values of the struct
   // however, we must pass a non-NULL value for increased chance of portability
   // see man page on times()
   struct tms ticks;
   *pTicks = times(&ticks);

   return Success();
}

Error ResourceUtilization::getChildPids(std::vector<pid_t>* pPids)
{
   // fetch child processes
   std::vector<core::system::ProcessInfo> children;
   Error error = core::system::getChildProcesses(pid_, &children);
   if (error)
      return error;

   // build a list of pids to check (including the parent)
   for (const core::system::ProcessInfo& child : children)
      pPids->push_back(child.pid);

   return Success();
}

Error ResourceUtilization::getProcessTicks(clock_t *pTicks)
{
   // build a list of pids to check (including the parent)
   std::vector<pid_t> pids = {pid_};
   Error error = getChildPids(&pids);
   if (error)
      return error;

   // add up the total cpu time for this process and all of its children
   *pTicks = 0;
   for (pid_t pid : pids)
   {
      FilePath statFile("/proc/" + safe_convert::numberToString(pid) + "/stat");

      // read ticks from stat file
      std::string userTicksStr;
      std::string sysTicksStr;
      Error error = readStatFields(statFile, 13, &userTicksStr, 14, &sysTicksStr);
      if (error)
      {
         // return an error if the root process exits so the caller knows when we're done
         if (pid == pid_)
            return error;

         // if a child exits we don't care
         continue;
      }

      // convert ticks strings into actual ticks
      clock_t userTicks = safe_convert::stringTo<clock_t>(userTicksStr, 0);
      clock_t sysTicks = safe_convert::stringTo<clock_t>(sysTicksStr, 0);

      *pTicks += (userTicks + sysTicks);
   }

   return Success();
}

Error ResourceUtilization::getCpuPercent(double *pPercent)
{
   int count = 0;
   while (count++ < 10) // upper-bound to ensure we do not lock the cpu
   {
      // get the latest process ticks
      clock_t procTicks = 0;
      Error error = getProcessTicks(&procTicks);
      if (error)
         return error;

      // get the latest system ticks
      clock_t systemTicks = 0;
      error = getSystemTicks(&systemTicks);
      if (error)
         return error;

      if (procTicks < lastProcTicks_ || systemTicks < lastSystemTicks_ || systemTicks == lastSystemTicks_)
      {
         // it is possible for the ticks to overflow and wraparound
         // if this occurs, we can not reliably give a measurement
         // simply try again - we also guard against the possibility that system ticks is the same as last call
         // which would cause a divide by zero
         lastProcTicks_ = procTicks;
         lastSystemTicks_ = systemTicks;
         continue;
      }

      // calculate cpu usage as a percentage of total system time
      *pPercent = (double)(procTicks - lastProcTicks_) / (double)(systemTicks - lastSystemTicks_) * 100.0;
      lastProcTicks_ = procTicks;
      lastSystemTicks_ = systemTicks;

      return Success();
   }

   // if we got here, that means for 10 iterations we could not get updated metrics
   // no error occurred, but either the system ticks did not change or the process ticks did not change
   // regardless, something is horribly wrong, so return an error
   return systemError(boost::system::errc::timed_out,
                      "Could not update process or system ticks",
                      ERROR_LOCATION);
}

Error ResourceUtilization::getCpuElapsedTimeSeconds(double* pElapsed)
{
   clock_t procTicks = 0;
   Error error = getProcessTicks(&procTicks);
   if (error)
      return error;

   // convert the clock ticks into seconds
   *pElapsed = ((double)procTicks / (double)clockTicksPerSecond_);

   return Success();
}

Error ResourceUtilization::getMemoryUsageMB(int type, double* pMemMb)
{
   // build a list of pids to check (including the parent)
   std::vector<pid_t> pids = {pid_};
   Error error = getChildPids(&pids);
   if (error)
      return error;

   // sum up the physical memory usage across all processes
   *pMemMb = 0.0;
   for (pid_t pid : pids)
   {
      FilePath statFile("/proc/" + safe_convert::numberToString(pid) + "/statm");

      // read desired size from stat file, measured in pages
      std::string val;
      Error error = readStatFields(statFile, type, &val);
      if (error)
      {
         // return an error if the root process exits so the caller knows when we're done
         if (pid == pid_)
            return error;

         // if a child exits we don't care
         continue;
      }
      uint64_t numPages = safe_convert::stringTo<uint64_t>(val, 0);

      // convert number of pages into actual megabytes of memory and add to total
      *pMemMb += convertNumPagesToSizeMB(numPages);
   }

   return Success();
}

Error ResourceUtilization::getPhysicalMemoryUsageMB(double* pPhysicalMemMb)
{
   return getMemoryUsageMB(PHYSICAL_MEMORY, pPhysicalMemMb);
}

Error ResourceUtilization::getVirtualMemoryUsageMB(double* pVirtualMemMb)
{
   return getMemoryUsageMB(VIRTUAL_MEMORY, pVirtualMemMb);
}

double ResourceUtilization::convertNumPagesToSizeMB(uint64_t numPages)
{
   return (double)(numPages * bytesPerPage_) / 1000000.0;
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
