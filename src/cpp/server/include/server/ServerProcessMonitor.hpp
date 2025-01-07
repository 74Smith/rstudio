/*
 * ServerProcessMonitor.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#ifndef SERVER_PROCESS_MONITOR_HPP
#define SERVER_PROCESS_MONITOR_HPP

#include <string>
#include <vector>

#include <boost/utility.hpp>

#include <shared_core/FilePath.hpp>
#include <core/BoostThread.hpp>

#include <core/system/Process.hpp>

namespace rstudio {
namespace server {

class ProcessMonitor;
ProcessMonitor& processMonitor();

class ProcessMonitor : boost::noncopyable
{
private:
   ProcessMonitor() : terminating_(false) {}
   friend ProcessMonitor& processMonitor();

public:

   // register a process to be run by the monitor -- must be done
   // during server initialization
   void registerProcess(
     const core::FilePath& executablePath,
     const std::vector<std::string>& args,
     const core::system::Options& environment,
     bool runAsRoot,
     const boost::function<bool(core::system::ProcessOperations&)>& onContinue =
         boost::function<bool(core::system::ProcessOperations&)>());

   // run all of the processes, monitoring them for termination (and restarting
   // them if they are terminated). this function is run immediately prior
   // to starting the http listener, and works on a background thread
   void runProcesses();

   // terminate all running processes
   void terminateProcesses(const boost::posix_time::time_duration& maxWait);

   // Begin manual terminating of child processes
   void stopMonitor();

private:

   class Process
   {
   public:
      Process(const core::FilePath& executablePath,
              const std::vector<std::string>& args,
              const core::system::Options& environment,
              bool runAsRoot,
              boost::function<bool(core::system::ProcessOperations&)> onContinue
             )
         : executablePath_(executablePath),
           args_(args),
           environment_(environment),
           runAsRoot_(runAsRoot),
           onContinue_(onContinue),
           launchTime_(boost::posix_time::not_a_date_time),
           fastExitCount_(0)
      {
      }

      core::FilePath executablePath() const { return executablePath_; }
      std::vector<std::string> args() const { return args_; }
      core::system::Options environment() const { return environment_; }
      bool runAsRoot() const { return runAsRoot_; }
      boost::function<bool(core::system::ProcessOperations&)> onContinue() const
      {
         return onContinue_;
      }
      int fastExitCount() const { return fastExitCount_; }

      void setLaunchTime()
      {
         launchTime_ = now();
      }

      void checkForFastExit(boost::posix_time::time_duration interval)
      {
         if ((launchTime_ + interval) > now())
            fastExitCount_++;
         else
            fastExitCount_ = 0;
      }

   private:
      boost::posix_time::ptime now() const
      {
         return boost::posix_time::microsec_clock::universal_time();
      }

   private:
      core::FilePath executablePath_;
      std::vector<std::string> args_;
      core::system::Options environment_;
      bool runAsRoot_;
      boost::function<bool(core::system::ProcessOperations&)> onContinue_;
      boost::posix_time::ptime launchTime_;
      int fastExitCount_;
   };

   // helper to launch a process
   void launchProcess(Process process);

   // handler for process
   void onProcessStderr(Process process, const std::string& output);
   void onProcessStdout(Process process, const std::string& output);
   void onProcessExit(Process process, int exitStatus);

   // thread main for running and monitoring processes
   void monitorMain();

private:
   // list of processes to run
   std::vector<Process> processes_;

   // process supervisor
   core::system::ProcessSupervisor supervisor_;

   // track the monitor thread
   boost::thread monitorThread_;

   // flag indicating that we are terminating
   bool terminating_;
};

} // namespace server
} // namespace rstudio

#endif // SERVER_PROCESS_MONITOR_HPP

