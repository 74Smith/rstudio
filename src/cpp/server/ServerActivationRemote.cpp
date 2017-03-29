/*
 * ServerActivationRemote.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#include "ServerActivation.hpp"
#include "ServerActivationRemote.hpp"

#include <core/system/Process.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessSupervisor.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace activation {
namespace {
void onStderr(const std::string& err)
{
   LOG_ERROR_MESSAGE("License manager error: " + err);
}

void onStdout(const std::string& output, 
              thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   // compute new state and log if necessary
   LicenseState state = parseLicenseState(output);
   if (state.status == LicenseExpired)
   {
      LOG_WARNING_MESSAGE("Unable to acquire or renew floating license lease; "
            "entering unlicensed state");
   }
   pLicenseState->set(state);
}

void onExit(int exitStatus, 
            thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   // the license manager stays running to keep the license lease alive; when
   // it terminates, we always treat the license as expired
   pLicenseState->set(LicenseState::expired());
}

} // anonymous namespace

void acquireLicense(const std::string& retrySeconds, 
      thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   // acquire path to license manager binary
   FilePath licenseManagerPath = getServerPathOption(kServerLicenseManagerPath);
   if (!licenseManagerPath.exists())
      pLicenseState->set(LicenseState::expired());

   core::system::ProcessOptions options;
   options.workingDir = licenseManagerPath.parent();
   options.detachSession = false;

   core::system::ProcessCallbacks cb;

   // set up callbacks 
   cb.onStdout = boost::bind(onStdout, _2, pLicenseState);
   cb.onStderr = boost::bind(onStderr, _2);
   cb.onExit = boost::bind(onExit, _1, pLicenseState);

   // instruct the license manager to acquire a lease on a floating license 
   std::vector<std::string> params;
   params.push_back("acquire-lease");
   if (!retrySeconds.empty())
      params.push_back(retrySeconds);

   process_supervisor::runProgram(
         licenseManagerPath.stem(), params, options, cb);
}

} // namespace activation
} // namespace server
} // namespace rstudio
