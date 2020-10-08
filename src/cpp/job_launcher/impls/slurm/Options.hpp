/*
 * Options.hpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#include <impls/OptionsBase.hpp>

#include <set>

#include <shared_core/FilePath.hpp>

#include "Constants.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

class Options;

struct SlurmConstraint
{
   std::string Name;
   std::string Option;

   SlurmConstraint() = default;

   // Intentionally not explicit to allow for finding on a string.
   SlurmConstraint(const std::string& name, const std::string& option = "") :
      Name(name),
      Option(option)
   {
   }

   bool operator<(const SlurmConstraint& rhs) const
   {
      return Name < rhs.Name;
   }
};

Options &options();

class Options : public OptionsBase
{
public:
   virtual ~Options() {}

   unsigned int maxOutputStreamSeconds() const { return maxOutputStreamSeconds_; }
   unsigned int maxOutputFileSeconds() const { return maxOutputFileSeconds_; }
   const std::string& slurmServiceUser() const { return slurmServiceUser_; }
   const std::string& profileConfig() const { return profileConfig_; }
   const std::string& userStoragePath() const { return userStoragePath_; }
   core::FilePath slurmBinPath() const { return core::FilePath(slurmBinPath_); }
   bool unprivileged() const { return unprivileged_; }
   const std::string& rsandboxPath() const { return rsandboxPath_; }
   bool verboseDebugLogs() const { return verboseDebugLogs_; }

   bool enableGpus() const { return enableGpus_; };
   const std::set<std::string>& gpuTypes() { return gpuTypes_; };
   bool enableGres() const { return enableGres_; };

   const std::set<SlurmConstraint>& constraints() { return constraints_; };

   bool allowRequeue() const { return allowRequeue_; };

protected:
   core::ProgramStatus readImpl(
      int argc,
      char * const argv[],
      const std::string& configFile,
      std::ostream& osWarnings,
      boost::program_options::options_description& program) override;

private:
   Options();
   friend Options& options();
   // COPYING: boost::noncopyable

   // General options
   unsigned int maxOutputStreamSeconds_;
   unsigned int maxOutputFileSeconds_;
   std::string slurmServiceUser_;
   std::string profileConfig_;
   std::string userStoragePath_;
   std::string slurmBinPath_;
   bool unprivileged_;
   std::string rsandboxPath_;
   bool verboseDebugLogs_;

   // Job Submission Options
   bool enableGpus_;
   std::set<std::string> gpuTypes_;
   bool enableGres_;

   std::set<SlurmConstraint> constraints_;

   bool allowRequeue_;
};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
