/*
 * SessionReaperOptions.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef SESSION_REAPER_OPTIONS_HPP
#define SESSION_REAPER_OPTIONS_HPP

#include <string>
#include <boost/utility.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace session_reaper {

// singleton
class Options;
Options& options();
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   std::string globalSessionsDir() const
   {
      return globalSessionsDir_;
   }

   std::string sharedStoragePath() const
   {
      return sharedStoragePath_;
   }

   bool multiSession() const
   {
      return multiSession_;
   }

   bool launcherSessions() const
   {
      return launcherSessions_;
   }

   bool sessionUseFileStorage() const
   {
      return sessionUseFileStorage_;
   }

private:
   std::string globalSessionsDir_;
   std::string sharedStoragePath_;
   bool multiSession_;
   bool launcherSessions_;
   bool sessionUseFileStorage_;
};

} // namespace launcher
} // namespace rstudio

#endif // SESSION_REAPER_OPTIONS_HPP

