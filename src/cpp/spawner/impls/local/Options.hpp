/*
 * Options.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_IMPLS_LOCAL_OPTIONS_HPP
#define SPAWNER_IMPLS_LOCAL_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <core/FilePath.hpp>
#include <core/ProgramOptions.hpp>
#include <core/ProgramStatus.hpp>

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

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
   virtual ~Options() {}
   core::ProgramStatus read(int argc,
                            char * const argv[],
                            std::ostream& osWarnings);

   core::FilePath scratchPath() { return core::FilePath(scratchPath_); }
   std::string rsandboxPath() { return rsandboxPath_; }
   unsigned int jobExpiryHours() { return jobExpiryHours_; }
   bool saveUnspecifiedOutput() { return saveUnspecifiedOutput_; }
   std::string serverUser() { return serverUser_; }
   unsigned int heartbeatIntervalSeconds() { return heartbeatIntervalSeconds_; }
   bool enableDebugLogging() { return enableDebugLogging_; }
   unsigned int threadPoolSize() { return threadPoolSize_; }

private:
   std::string scratchPath_;
   std::string rsandboxPath_;
   unsigned int jobExpiryHours_;
   bool saveUnspecifiedOutput_;
   std::string serverUser_;
   bool enableDebugLogging_;
   unsigned int threadPoolSize_;
   unsigned int heartbeatIntervalSeconds_;
};

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_OPTIONS_HPP


