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

#include <impls/OptionsBase.hpp>

#include "Constants.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

class Options;

Options &options();

class Options : public OptionsBase
{
public:
   virtual ~Options() {}

   const std::string& slurmServiceUser() const { return slurmServiceUser_; }
   const std::string& profileConfig() const { return profileConfig_; }

   bool useSSH() const { return useSSH_; }
   const std::string& sshCommand() const { return sshCommand_; }
   const std::string& sshKeyPath() const { return sshKeyPath_; }
   const std::string& sshHost() const { return sshHost_; }
   unsigned int sshPort() const { return sshPort_; }
   const std::string& rootUser() const { return rootUser_; }
   bool runSshAsRoot() const { return runSshAsRoot_; }

protected:
   core::ProgramStatus readImpl(
      int argc,
      char * const argv[],
      const std::string& configFile,
      std::ostream& osWarnings,
      boost::program_options::options_description& program) override;

private:
   Options() : OptionsBase(kConfDefaultFile) {}
   friend Options& options();
   // COPYING: boost::noncopyable

   // General options
   std::string slurmServiceUser_;
   std::string profileConfig_;

   // SSH Options
   bool useSSH_;
   std::string sshCommand_;
   std::string sshKeyPath_;
   std::string sshHost_;
   unsigned int sshPort_;
   std::string rootUser_;
   bool runSshAsRoot_;
};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
