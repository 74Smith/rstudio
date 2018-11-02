/*
 * Options.hpp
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

#ifndef LAUNCHER_IMPLS_SLURM_OPTIONS_HPP
#define LAUNCHER_IMPLS_SLURM_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <core/FilePath.hpp>
#include <core/ProgramOptions.hpp>
#include <core/ProgramStatus.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

class Options;
Options& options();

class Options : boost::noncopyable
{

public:
   virtual ~Options() {}
   core::ProgramStatus read(int argc,
                            char * const argv[],
                            std::ostream& osWarnings);

   core::FilePath scratchPath() const { return core::FilePath(scratchPath_); }
   unsigned int jobExpiryHours() const { return jobExpiryHours_; }
   std::string serverUser() const { return serverUser_; }
   bool enableDebugLogging() const { return enableDebugLogging_; }
   unsigned int threadPoolSize() const { return threadPoolSize_; }
   unsigned int heartbeatIntervalSeconds() const { return heartbeatIntervalSeconds_; }

private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable

   std::string scratchPath_;
   unsigned int jobExpiryHours_;
   std::string serverUser_;
   bool enableDebugLogging_;
   unsigned int threadPoolSize_;
   unsigned int heartbeatIntervalSeconds_;
};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
