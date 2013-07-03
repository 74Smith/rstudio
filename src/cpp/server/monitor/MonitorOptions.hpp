/*
 * MonitorOptions.hpp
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

#ifndef MONITOR_OPTIONS_HPP
#define MONITOR_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <core/FilePath.hpp>

#include <monitor/MonitorConstants.hpp>

namespace core {
   class ProgramStatus;
}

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

   bool rrdEnabled() const { return rrdEnabled_; }
   std::string rrdRrdtoolBinary() const { return rrdRrdtoolBinary_; }
   bool graphiteEnabled() const { return graphiteEnabled_; }
   std::string graphiteHost() const { return graphiteHost_; }
   std::string graphitePort() const { return graphitePort_; }

   int intervalSeconds() const { return intervalSeconds_; }

   std::string sharedSecret() const { return sharedSecret_; }

private:
   std::string domainSocket_;
   std::string dataPath_;
   bool stderrEnabled_;
   bool rrdEnabled_;
   std::string rrdRrdtoolBinary_;
   bool graphiteEnabled_;
   std::string graphiteHost_;
   std::string graphitePort_;
   int intervalSeconds_;
   std::string sharedSecret_;
};

} // namespace monitor

#endif // MONITOR_OPTIONS_HPP

