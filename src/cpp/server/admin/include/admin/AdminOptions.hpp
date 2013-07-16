/*
 * AdminOptions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#ifndef ADMIN_OPTIONS_HPP
#define ADMIN_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <core/FilePath.hpp>

#include <monitor/MonitorConstants.hpp>

namespace core {
   class ProgramStatus;
}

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
      return monitorDataPath().childPath(kMonitorRrdDir);
   }

   core::FilePath logPath() const
   {
      return monitorDataPath().childPath(kMonitorLogDir);
   }

   core::FilePath eventsPath() const
   {
      return monitorDataPath().childPath(kMonitorEventsDir);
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
   
private:
   std::string monitorDataPath_;
   std::string monitorSharedSecret_;
   std::string wwwPath_;
   std::string metricsPath_;
   int monitorMinuteArchiveDays_;
   std::string rrdRrdtoolBinary_;
   std::string upstreamVersion_;
};

} // namespace admin

#endif // ADMIN_OPTIONS_HPP

