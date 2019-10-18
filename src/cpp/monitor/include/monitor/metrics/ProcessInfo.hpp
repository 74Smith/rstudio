/*
 * ProcessInfo.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <boost/date_time/posix_time/posix_time.hpp>

#include <shared_core/FilePath.hpp>
#include <core/system/System.hpp>

namespace rstudio {
namespace monitor {
namespace metrics {

struct CpuTimes
{
   CpuTimes()
      : user(0), system(0)
   {
   }

   CpuTimes(double user, double system)
      : user(user), system(system)
   {
   }

   double user;
   double system;
};

struct MemoryInfo
{
   MemoryInfo()
      : rss(0), vms(0)
   {
   }

   MemoryInfo(double rss, double vms)
      : rss(rss), vms(vms)
   {
   }

   double rss;
   double vms;
};


struct UserIds
{
   UserIds()
      : real(0), effective(0), saved(0)
   {
   }

   UserIds(uid_t real, uid_t effective, uid_t saved)
      : real(real), effective(effective), saved(saved)
   {
   }

   uid_t real;
   uid_t effective;
   uid_t saved;
};


class ProcessInfo
{
public:
   explicit ProcessInfo(PidType pid);

   bool empty() const { return name_.empty(); }

   PidType pid() const { return pid_; }
   PidType ppid() const { return ppid_; }
   std::string name() const { return name_; }
   std::string state() const { return state_; }
   std::vector<std::string> arguments() const { return arguments_; }

   core::Error userIds(UserIds* pUserIds) const;
   core::Error username(std::string* pUsername) const;
   core::Error cpuTimes(CpuTimes* pCpuTimes) const;
   core::Error cpuPercent(boost::posix_time::time_duration interval,
                          double *pCpuPercent) const;
   core::Error memoryInfo(MemoryInfo* pMemoryInfo) const;
   core::Error memoryPercent(double* pMemoryPercent) const;
   core::Error creationTime(boost::posix_time::ptime* pCreationTime) const;

   static void logErrorIfNecessary(const core::Error& error,
                                   const core::ErrorLocation& location);

private:
   core::FilePath procDir_;
   PidType pid_;
   PidType ppid_;
   std::string name_;
   std::string state_;
   std::vector<std::string> arguments_;
};

typedef boost::function<bool(const ProcessInfo&)> ProcessFilter;

std::vector<ProcessInfo> getProcessesByFilter(ProcessFilter filter);

std::vector<ProcessInfo> getProcesses(const std::string& named = std::string());

std::vector<ProcessInfo> getProcesses(const std::vector<PidType>& pids);

typedef std::map<std::string,std::vector<ProcessInfo> > ProcessesByUser;
ProcessesByUser getProcessesByUser(const std::string& named = std::string());

bool getProcessArgument(const std::vector<std::string>& args,
                        const std::string& whichArg,
                        std::string *pOutValue);

} // namespace metrics
} // namespace monitor
} // namespace rstudio
