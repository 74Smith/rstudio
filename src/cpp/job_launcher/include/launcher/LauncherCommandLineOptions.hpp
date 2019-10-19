/*
 * LauncherCommandLineOptions.hpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#ifndef LAUNCHER_COMMAND_LINE_OPTIONS_HPP
#define LAUNCHER_COMMAND_LINE_OPTIONS_HPP

#include <string>
#include <map>
#include <iosfwd>

#include <boost/utility.hpp>

#include <shared_core/FilePath.hpp>
#include <core/ProgramOptions.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/Types.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace job_launcher {

// singleton
class CommandLineOptions ;
CommandLineOptions& options();

class CommandLineOptions : boost::noncopyable
{
private:
   CommandLineOptions() {}
   friend CommandLineOptions& options();
   // COPYING: boost::noncopyable

public:
   virtual ~CommandLineOptions() {}
   core::ProgramStatus read(int argc,
                            char * const argv[],
                            std::ostream& osWarnings);

   bool checkVersion() const
   {
      return checkVersion_;
   }

   std::string configFile() const
   {
      return configFile_;
   }

private:
   bool checkVersion_;
   bool testConfig_;
   std::string configFile_;
};

} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_COMMAND_LINE_OPTIONS_HPP

