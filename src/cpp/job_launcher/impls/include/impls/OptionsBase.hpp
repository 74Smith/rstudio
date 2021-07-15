/*
* OptionsBase.hpp
*
* Copyright (C) 2021 by RStudio, PBC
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

#ifndef LAUNCHER_IMPLS_OPTIONS_BASE_HPP
#define LAUNCHER_IMPLS_OPTIONS_BASE_HPP

#include <string>

#include <boost/noncopyable.hpp>

#include <shared_core/FilePath.hpp>
#include <core/ProgramStatus.hpp>

namespace rstudio_boost {
namespace program_options {
   class options_description;
}
}

namespace rstudio {
namespace job_launcher {
namespace impls {

class OptionsBase : boost::noncopyable
{
public:
   virtual ~OptionsBase() {}
   core::ProgramStatus read(
      int argc,
      char * const argv[],
      std::ostream& osWarnings);

   const std::string& pluginName() const { return pluginName_; }
   core::FilePath scratchPath() const { return core::FilePath(scratchPath_); }
   core::FilePath loggingDir() const { return core::FilePath(loggingDir_); }
   unsigned int jobExpiryHours() const { return jobExpiryHours_; }
   const std::string& serverUser() const { return serverUser_; }
   bool enableDebugLogging() const { return enableDebugLogging_; }
   unsigned int threadPoolSize() const { return threadPoolSize_; }
   unsigned int heartbeatIntervalSeconds() const { return heartbeatIntervalSeconds_; }
   const std::string& launcherConfigFile() const { return launcherConfigFile_; }

protected:
   OptionsBase(std::string defaultConfigFile) :
      defaultConfigFile_(std::move(defaultConfigFile)) {}

   virtual core::ProgramStatus readImpl(
      int argc,
      char * const argv[],
      const std::string& configFile,
      std::ostream& osWarnings,
      boost::program_options::options_description& program) = 0;

private:
   const std::string defaultConfigFile_;

   std::string pluginName_;
   std::string scratchPath_;
   std::string loggingDir_;
   unsigned int jobExpiryHours_;
   std::string serverUser_;
   bool enableDebugLogging_;
   unsigned int threadPoolSize_;
   unsigned int heartbeatIntervalSeconds_;
   std::string launcherConfigFile_;

};

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
