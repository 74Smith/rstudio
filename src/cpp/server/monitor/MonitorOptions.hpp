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

#include <core/FilePath.hpp>

#include <monitor/MonitorConstants.hpp>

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

   core::FilePath dataPath() const
   {
      return core::FilePath(dataPath_.c_str());
   }

   core::FilePath rrdPath() const
   {
      return dataPath().childPath(kMonitorRrdDir);
   }

   core::FilePath logPath() const
   {
      return dataPath().childPath(kMonitorLogDir);
   }

   core::FilePath eventsPath() const
   {
      return dataPath().childPath(kMonitorEventsDir);
   }

   core::FilePath commandsPath() const
   {
      return dataPath().childPath(kMonitorCommandsDir);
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

   bool auditCommands() const { return auditCommands_; }

   int intervalSeconds() const { return intervalSeconds_; }

   std::string sharedSecret() const { return sharedSecret_; }

private:
   std::string domainSocket_;
   std::string dataPath_;
   bool createDataDirs_;
   bool rstudioSessionMetrics_;
   bool stderrEnabled_;
   bool rrdEnabled_;
   std::string rrdRrdtoolBinary_;
   bool graphiteEnabled_;
   std::string graphiteHost_;
   std::string graphitePort_;
   std::string graphiteClientId_;
   bool auditCommands_;
   int intervalSeconds_;
   std::string sharedSecret_;
};

} // namespace monitor
} // namespace rstudio

#endif // MONITOR_OPTIONS_HPP

