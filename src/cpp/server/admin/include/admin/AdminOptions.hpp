/*
 * AdminOptions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, PBC
 *
 */

#ifndef ADMIN_OPTIONS_HPP
#define ADMIN_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <shared_core/FilePath.hpp>

#include <monitor/MonitorConstants.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace admin {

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


   core::FilePath monitorDataPath() const
   {
      return core::FilePath(monitorDataPath_.c_str());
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

   std::string monitorSharedSecret() const
   {
      return std::string(monitorSharedSecret_.c_str());
   }

   int monitorMinuteArchiveDays() const
   {
      return monitorMinuteArchiveDays_;
   }

   std::string rrdRrdtoolBinary() const
   {
      return rrdRrdtoolBinary_.c_str();
   }

   core::FilePath wwwPath() const
   {
      return core::FilePath(wwwPath_.c_str());
   }

   core::FilePath metricsPath() const
   {
      return core::FilePath(metricsPath_.c_str());
   }

   std::string upstreamVersion() const
   {
      return upstreamVersion_.c_str();
   }

   bool iFrameEmbedding() const
   {
      return iFrameEmbedding_;
   }

   bool legacyCookies() const
   {
      return legacyCookies_;
   }

   bool iFrameLegacyCookies() const
   {
      return iFrameEmbedding_ && legacyCookies_;
   }

   const std::string& wwwFrameOrigin() const 
   {
      return wwwFrameOrigin_;
   }

   bool monitorLogUseServerTimeZone() const
   {
      return monitorLogUseServerTimeZone_;
   }

   bool launcherSessions() const
   {
      return launcherSessions_;
   }

   const std::string& rpcSharedSecret() const
   {
      return rpcSharedSecret_;
   }
   
private:
   std::string monitorDataPath_;
   std::string monitorSharedSecret_;
   std::string wwwPath_;
   std::string metricsPath_;
   std::string wwwFrameOrigin_;
   bool iFrameEmbedding_;
   bool legacyCookies_;
   int monitorMinuteArchiveDays_;
   std::string rrdRrdtoolBinary_;
   std::string upstreamVersion_;
   bool monitorLogUseServerTimeZone_;
   bool launcherSessions_;
   std::string rpcSharedSecret_;
};

} // namespace admin
} // namespace rstudio

#endif // ADMIN_OPTIONS_HPP

