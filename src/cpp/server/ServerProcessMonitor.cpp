/*
 * ServerProcessMonitor.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <server/ServerProcessMonitor.hpp>

#include <boost/algorithm/string/predicate.hpp>

#include <core/Thread.hpp>
#include <core/BoostThread.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Process.hpp>
#include <core/Algorithm.hpp>

#include <server/ServerOptions.hpp>

#ifndef __APPLE__
#include <sys/types.h>
#include <sys/prctl.h>
#include <signal.h>
#endif

#include "server-config.h"

// exit status which we shouldn't log in development mode
#ifdef __APPLE__
   #define kNoLogExitStatus 31
#else
   #define kNoLogExitStatus 12
#endif

using namespace rstudio::core;

namespace rstudio {
namespace server {

namespace {

// code we execute after fork and before exec
void onAfterFork(bool runAsRoot, std::string runAsUser)
{
   if (runAsRoot && !core::system::effectiveUserIsRoot())
   {
      Error error = core::system::restorePriv();
      if (error)
         LOG_ERROR(error);
   }

   if (!runAsRoot && core::system::realUserIsRoot())
   {
      Error error = core::system::restorePriv();
      if (error)
         LOG_ERROR(error);

      error = core::system::permanentlyDropPriv(runAsUser);
      if (error)
         LOG_ERROR(error);
   }

#ifndef __APPLE__
   // set a bit indicating we want to die when our parent dies
   // this is extra protection since we already send a SIGTERM
   // in terminateProcesses below
   int res = ::prctl(PR_SET_PDEATHSIG, SIGTERM);
   if (res == -1)
      LOG_ERROR(systemError(errno, ERROR_LOCATION));
#endif
}

bool logProcessStderr(const std::string& processName,
                      const std::string& output)
{
    // screen out rsession-run abort errors
    using namespace boost::algorithm;
    if ((processName == "rserver-launcher") &&
        contains(output, "rsession-run") &&
        contains(output, "/bin/bash --login"))
    {
       return false;
    }
    // screen out Java INFO log errors
    else if ((processName == "rserver-launcher") &&
              contains(output, "INFO"))
    {
       return false;
    }
    // Screen out rserver-monitor errors if it's using an stderr logger type to avoid recursive logging.
    else if ((processName == "rserver-monitor") &&
       (system::loggerType("rserver-monitor") == log::LoggerType::kStdErr))
    {
       return false;
    }
    else
    {
       return true;
    }
}

} // anonymous namespace

ProcessMonitor& processMonitor()
{
   static ProcessMonitor instance;
   return instance;
}

void ProcessMonitor::registerProcess(
      const FilePath& executablePath,
      const std::vector<std::string>& args,
      const core::system::Options& environment,
      bool runAsRoot,
      const boost::function<bool(core::system::ProcessOperations&)>& onContinue)
{
   Process process(executablePath,
                   args,
                   environment,
                   runAsRoot && core::system::realUserIsRoot(),
                   onContinue);

   processes_.push_back(process);
}

void ProcessMonitor::runProcesses()
{
   thread::safeLaunchThread(boost::bind(&ProcessMonitor::monitorMain, this),
                            &monitorThread_);
}

// terminate all running processes
void ProcessMonitor::terminateProcesses(
                    const boost::posix_time::time_duration& maxWait)
{
   if (monitorThread_.joinable())
   {
      monitorThread_.interrupt();

      // wait for for the thread to stop
      if (!monitorThread_.timed_join(maxWait))
      {
         LOG_WARNING_MESSAGE("process monitor thread didn't stop on its own");
      }

      monitorThread_.detach();
   }
}


// thread to run the processes
void ProcessMonitor::monitorMain()
{
   try
   {
      // launch all of the processes
      std::for_each(processes_.begin(),
                    processes_.end(),
                    boost::bind(&ProcessMonitor::launchProcess, this, _1));

      // poll the process supervisor
      while(true)
      {
         supervisor_.poll();
         boost::this_thread::sleep(boost::posix_time::milliseconds(100));
      }
   }
   catch(const boost::thread_interrupted& e)
   {
      terminating_ = true;
      supervisor_.terminateAll();
      supervisor_.wait();
   }
   CATCH_UNEXPECTED_EXCEPTION
}

// launch a process
void ProcessMonitor::launchProcess(Process proc)
{
   proc.setLaunchTime();

   core::system::ProcessOptions options;
   if (!proc.environment().empty())
      options.environment = proc.environment();
   options.callbacksRequireMainThread = false;
   options.onAfterFork = boost::bind(onAfterFork,
                                     proc.runAsRoot(),
                                     server::options().serverUser());

   core::system::ProcessCallbacks cb;
   cb.onContinue = proc.onContinue();
   cb.onStdout = boost::bind(&ProcessMonitor::onProcessStdout, this, proc, _2);
   cb.onStderr = boost::bind(&ProcessMonitor::onProcessStderr, this, proc, _2);
   cb.onExit = boost::bind(&ProcessMonitor::onProcessExit, this, proc, _1);
   Error error = supervisor_.runProgram(
            proc.executablePath().getAbsolutePath(),
            proc.args(),
            options,
            cb);

   if (error)
      LOG_ERROR(error);
}

// process stderr handler
void ProcessMonitor::onProcessStdout(Process process,
                                     const std::string& output)
{
   if (core::system::stdoutIsTerminal())
   {
      std::cerr << output;
   }
   else
   {
      std::string processName = process.executablePath().getFilename();
      for (const std::string& line : algorithm::split(output, "\n"))
      {
         if (line.empty())
            continue;
         LOG_INFO_MESSAGE(processName + ": " + line);
      }
   }
}

// process stderr handler
void ProcessMonitor::onProcessStderr(Process process,
                                     const std::string& output)
{
   if (core::system::stderrIsTerminal())
   {
      std::cerr << output;
   }
   else
   {
      std::string processName = process.executablePath().getFilename();
      if (logProcessStderr(processName, output))
      {
         for (const std::string& line : algorithm::split(output, "\n"))
         {
            if (line.empty())
               continue;
            if (line.find("Warning") == 0)
            {
               LOG_WARNING_MESSAGE(processName + ": " + line);
            }
            else
            {
               LOG_ERROR_MESSAGE(processName + ": " + line);
            }
         }
      }
   }
}

// process exit handler (relaunches the process)
void ProcessMonitor::onProcessExit(Process process, int exitStatus)
{
   // don't relaunch if we are terminating
   if (terminating_)
      return;

   // log a warning
   std::ostringstream ostr;
   ostr << "Process " << process.executablePath() << " terminated unexpectedly "
           "(status " << exitStatus << ")";

   // don't log USR2 exits in development mode
   bool logWarning = true;
#ifdef RSTUDIO_DEVELOPMENT
   logWarning = exitStatus != kNoLogExitStatus;
#endif
   if (logWarning)
      LOG_WARNING_MESSAGE(ostr.str());

   // check for fast exits
   const int kFastExitMax = 10;
   process.checkForFastExit(boost::posix_time::seconds(5));
   if (process.fastExitCount() > kFastExitMax)
   {
      // log a warning and stop trying
       std::ostringstream ostr;
       ostr << "Stopping attempts to launch " << process.executablePath() <<
               " after " << kFastExitMax << " tries.";
       LOG_ERROR_MESSAGE(ostr.str());
   }
   else
   {
      // relaunch the process
      launchProcess(process);
   }
}

} // namespace server
} // namespace rstudio

