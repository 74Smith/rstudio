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

#ifndef LAUNCHER_IMPLS_KUBERNETES_OPTIONS_HPP
#define LAUNCHER_IMPLS_KUBERNETES_OPTIONS_HPP

#include <impls/OptionsBase.hpp>
#include <impls/Job.hpp>

#include "Constants.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

// singleton
class Options ;
Options& options();   
   
class Options : public OptionsBase
{
private:
   Options() : OptionsBase(kConfDefaultFile) { }
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   virtual ~Options() {}

   // process config
   unsigned int watchTimeoutSeconds() const { return watchTimeoutSeconds_; }
   const std::string& apiUrl() const { return apiUrl_; }
   bool verifySslCerts() const { return verifySslCerts_; }
   const std::string& certificateAuthority() const { return certificateAuthority_; }
   unsigned int fetchLimit() { return fetchLimit_; }
   const std::string& authToken() const { return authToken_; }
   const std::string& profileConfig() const { return profileConfig_; }
   const std::string& kubernetesNamespace() const { return kubernetesNamespace_; }

protected:
   core::ProgramStatus readImpl(
      int argc,
      char * const argv[],
      const std::string& configFile,
      std::ostream& osWarnings,
      boost::program_options::options_description& program) override;

private:
   unsigned int watchTimeoutSeconds_;
   std::string apiUrl_;
   bool verifySslCerts_;
   std::string certificateAuthority_;
   unsigned int fetchLimit_;
   std::string authToken_;
   std::string profileConfig_;
   std::string kubernetesNamespace_;
};

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_KUBERNETES_OPTIONS_HPP


