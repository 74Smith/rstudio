/*
 * Options.cpp
 *
 * Copyright (C) 2018-20 by RStudio, PBC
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

#include "Options.hpp"

#include <boost/thread.hpp>

#include <core/ProgramOptions.hpp>
#include <core/system/Xdg.hpp>

#include <launcher/ConfigConstants.hpp>
#include <launcher/plugins/Plugin.hpp>

#include <impls/Util.hpp>
#include <impls/OptionsBase.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;

Options& options()
{
   static Options instance ;
   return instance ;
}

Options::Options():
    OptionsBase(core::system::xdg::systemConfigFile(kConfDefaultFile).getAbsolutePath())
{
}

core::ProgramStatus Options::readImpl(
   int argc,
   char * const argv[],
   const std::string& configFile,
   std::ostream& osWarnings,
   boost::program_options::options_description& program)
{
   using namespace boost::program_options;
   program.add_options()
      ("api-url",
       value<std::string>(&apiUrl_),
       "URL of the Kubernetes API")
      ("verify-ssl-certs",
       value<bool>(&verifySslCerts_)->default_value(true),
       "whether or not to enforce validation of ssl certificates when connecting to the api-url")
      ("certificate-authority",
       value<std::string>(&certificateAuthority_)->default_value(""),
       "base64-encoded certificate authority - leave blank to use the system trusted root store")
      ("fetch-limit",
       value<unsigned int>(&fetchLimit_)->default_value(500),
       "maximum amount of objects to fetch for getting various collections from the Kubernetes API")
      ("auth-token",
       value<std::string>(&authToken_),
       "auth token to use for authenticating with Kubernetes")
      ("watch-timeout-seconds",
       value<unsigned int>(&watchTimeoutSeconds_)->default_value(300), // 5 minutes
       "timeout for watch endpoints - recommended to have a proactive timeout to prevent hanging streams")
      ("profile-config",
       value<std::string>(&profileConfig_)->default_value(
           core::system::xdg::systemConfigFile(kProfilesDefaultFile).getAbsolutePath()),
       "path to profile configuration")
      ("kubernetes-namespace",
       value<std::string>(&kubernetesNamespace_)->default_value("rstudio"),
       "kubernetes namespace to create jobs in");

   program_options::OptionsDescription optionsDesc("rstudio-kubernetes-launcher", configFile);

   // register command line and file sources for config parsing
   optionsDesc.commandLine.add(program);
   optionsDesc.configFile.add(program);

   // read configuration
   ProgramStatus status = program_options::read(optionsDesc, argc, argv, false, true);
   if (status.exit())
      return status;

   if (profileConfig_ != kProfilesDefaultFile)
   {
      if (!FilePath(profileConfig_).exists())
      {
         osWarnings << "Specified profiles path " << profileConfig_ <<
                       " does not exist. Profiles will not be loaded" << std::endl;
      }
   }

   return status;
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
