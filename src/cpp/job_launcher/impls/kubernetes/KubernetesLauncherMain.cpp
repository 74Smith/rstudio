/*
 * KubernetesLauncherMain.cpp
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

#include <server_core/http/SecureCookie.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/EntryPoint.hpp>

#include "Api.hpp"
#include "Constants.hpp"
#include "Options.hpp"
#include "UserProfiles.hpp"

using namespace rstudio::core;
using namespace rstudio::job_launcher;

int main(int argc, char** argv)
{
   impls::kubernetes::Options& options = impls::kubernetes::options();
   boost::shared_ptr<impls::FrameworkCommunicator> comms;
   ProgramStatus status = impls::entry_point::initialize(
      argc,
      argv,
      "rstudio-kubernetes-launcher",
      &options,
      comms);

   if (status.exit())
   {
      return status.exitCode();
   }

   // load user profiles
   boost::shared_ptr<impls::kubernetes::UserProfiles> pProfiles =
         boost::make_shared<impls::kubernetes::UserProfiles>();
   Error error = pProfiles->load(options.profileConfig());
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // initialize api to process requests from launcher framework
   boost::shared_ptr<impls::kubernetes::Api> api(new impls::kubernetes::Api(
                                                    options.apiUrl(),
                                                    options.authToken(),
                                                    options.kubernetesNamespace(),
                                                    options.verifySslCerts(),
                                                    options.certificateAuthority(),
                                                    options.fetchLimit(),
                                                    options.watchTimeoutSeconds(),
                                                    boost::posix_time::hours(options.jobExpiryHours()),
                                                    boost::posix_time::hours(1),
                                                    pProfiles,
                                                    comms));

   return impls::entry_point::run(api, comms);
}
