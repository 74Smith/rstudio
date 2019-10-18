/*
 * MonitorOptions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_OPTIONS_HPP
#define MONITOR_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <shared_core/FilePath.hpp>

#include <monitor/Monitor.hpp>
#include <monitor/MonitorConstants.hpp>
#include <monitor/audit/AuditConstants.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace monitor {

// singleton
class Options ;
Options& options();   
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   std::string domainSocket() const { return domainSocket_; }

   bool stderrEnabled() const { return stderrEnabled_; }

   core::FilePath monitorDataPath() const
   {
      return core::FilePath(monitorDataPath_.c_str());
   }

   core::FilePath auditDataPath() const
   {
      return core::FilePath(auditDataPath_.c_str());
   }

   core::FilePath rrdPath() const
   {
      return monitorDataPath().completeChildPath(kMonitorRrdDir);
   }

   core::FilePath logPath() const
   {
      return monitorDataPath().completeChildPath(kMonitorLogDir);
   }

   core::FilePath eventsPath() const
   {
      return monitorDataPath().completeChildPath(kMonitorEventsDir);
   }

   core::FilePath commandsPath() const
   {
      return monitorDataPath().completeChildPath(kMonitorCommandsDir);
   }

   core::FilePath rConsolePath() const
   {
      return auditDataPath().completeChildPath(kAuditRConsoleDir);
   }

   core::FilePath rSessionsPath() const
   {
      return auditDataPath().completeChildPath(kAuditRSessionsDir);
   }

   int auditRConsoleUserLimitMonths() const
   {
      return auditRConsoleUserLimitMonths_;
   }

   int auditRConsoleUserLimitMb() const
   {
      return auditRConsoleUserLimitMb_;
   }

   bool auditRConsoleCompress() const
   {
      return auditRConsoleCompress_;
   }

   AuditRecordFormat auditRConsoleRecordFormat() const
   {
      return auditRConsoleRecordFormat_;
   }

   int auditRSessionsLimitMonths() const
   {
      return auditRSessionsLimitMonths_;
   }

   int auditRSessionsLimitMb() const
   {
      return auditRSessionsLimitMb_;
   }

   AuditRecordFormat auditRSessionsRecordFormat() const
   {
      return auditRSessionsRecordFormat_;
   }

   bool createDataDirs() const
   {
      return createDataDirs_;
   }

   bool rstudioSessionMetrics() const
   {
      return rstudioSessionMetrics_;
   }

   bool rrdEnabled() const { return rrdEnabled_; }
   std::string rrdRrdtoolBinary() const { return rrdRrdtoolBinary_; }
   bool graphiteEnabled() const { return graphiteEnabled_; }
   std::string graphiteHost() const { return graphiteHost_; }
   std::string graphitePort() const { return graphitePort_; }
   std::string graphiteClientId() const { return graphiteClientId_; }

   std::string auditRConsole() const { return auditRConsole_; }
   bool auditRSessions() const { return auditRSessions_; }

   int intervalSeconds() const { return intervalSeconds_; }

   std::string sharedSecret() const { return sharedSecret_; }

private:
   std::string domainSocket_;
   std::string monitorDataPath_;
   std::string auditDataPath_;
   bool createDataDirs_;
   bool rstudioSessionMetrics_;
   bool stderrEnabled_;
   bool rrdEnabled_;
   std::string rrdRrdtoolBinary_;
   bool graphiteEnabled_;
   std::string graphiteHost_;
   std::string graphitePort_;
   std::string graphiteClientId_;
   std::string auditRConsole_;
   int auditRConsoleUserLimitMonths_;
   int auditRConsoleUserLimitMb_;
   bool auditRConsoleCompress_;
   AuditRecordFormat auditRConsoleRecordFormat_;
   bool auditRSessions_;
   int auditRSessionsLimitMonths_;
   int auditRSessionsLimitMb_;
   AuditRecordFormat auditRSessionsRecordFormat_;
   int intervalSeconds_;
   std::string sharedSecret_;
};

} // namespace monitor
} // namespace rstudio

#endif // MONITOR_OPTIONS_HPP

