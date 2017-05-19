/*
 * Sessions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/sessions/Sessions.hpp>

#include <boost/bind.hpp>
#include <boost/regex.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/split.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/r_util/RSessionContext.hpp>
#include <core/system/Environment.hpp>

#include <monitor/metrics/ProcessInfo.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>

#include <session/SessionPidToContext.hpp>

#define kSessionTmpDir "/tmp/rstudio-rsession"

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace sessions {

namespace {

} // anonymous namespace

using namespace monitor::metrics;

bool getProcessArgument(const std::vector<std::string>& args, const std::string& whichArg, std::string *pOutValue)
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

Error getActiveSessions(
   boost::function<void(const std::vector<SessionInfo>&)> onCompleted)
{
   // get process info
   std::vector<ProcessInfo> processes = getProcesses("rsession");
   std::vector<SessionInfo> sessions;
   BOOST_FOREACH(const ProcessInfo& proc, processes)
   {
      SessionInfo sessionInfo;
      sessionInfo.pid = proc.pid();

      Error error = proc.creationTime(&sessionInfo.startTime);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      error = proc.username(&sessionInfo.username);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      CpuTimes cpuTimes;
      error = proc.cpuTimes(&cpuTimes);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }
      sessionInfo.cpu = cpuTimes.user + cpuTimes.system;

      error = proc.cpuPercent(boost::posix_time::milliseconds(50),
                              &sessionInfo.cpuPercent);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      MemoryInfo memInfo;
      error = proc.memoryInfo(&memInfo);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }
      sessionInfo.memory = memInfo.rss;

      error = proc.memoryPercent(&sessionInfo.memoryPercent);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      std::vector<std::string> arguments = proc.arguments();

      bool success = true;
      success = getProcessArgument(arguments, "-p", &sessionInfo.project);
      success = success && getProcessArgument(arguments, "-s", &sessionInfo.sessionId);

      if (!success)
      {
         // could not get project or session value so we cannot determine if this is a child process
         // report it just in case it is not
         sessions.push_back(sessionInfo);
         continue;
      }

      // check for the existence of the session pid file
      // the file is found in the full project directory or the empty project directory
      // if the file is there but the pids do not match, this is a child session
      // do not report child sessions
      FilePath pidFile1(std::string(kSessionTmpDir) + "/" + sessionInfo.username + "-ds/" + sessionInfo.project + "/" + sessionInfo.sessionId + ".pid");
      FilePath pidFile2(std::string(kSessionTmpDir) + "/" + sessionInfo.username + "-ds/" + kProjectNoneId + "/" + sessionInfo.sessionId + ".pid");
      if (pidFile1.exists() || pidFile2.exists())
      {
         FilePath existingPidFile = pidFile1.exists() ? pidFile1 : pidFile2;

         std::string pidStr = session::readPid(existingPidFile);
         pid_t pid = safe_convert::stringTo<pid_t>(pidStr, 0);
         if (pid != 0)
         {
            if (pid == sessionInfo.pid)
            {
               sessions.push_back(sessionInfo);
            }
         }
      }
   }

   onCompleted(sessions);
   return Success();
}


} // namesapce sessions
} // namespace admin
} // namespace rstudio



