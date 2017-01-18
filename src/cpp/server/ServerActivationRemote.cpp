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

#include "ServerActivationRemote.hpp"

#include <core/system/Process.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace activation {

void acquireLicense(core::system::ProcessSupervisor& supervisor, 
                    thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   // acquire path to license manager binary
   FilePath licenseManagerPath = getServerPathOption(kServerLicenseManagerPath);
   if (!licenseManagerPath.exists())
      pLicenseState->set(LicenseState::expired());

   core::system::ProcessOptions options;
   options.workingDir = licenseManagerPath.parent();
   options.detachSession = true;

   core::system::ProcessCallbacks cb;
   // set up callbacks (TODO)
   // cb.onStdout = boost::bind(onStdOut, pLicenseState, _1);
   // cb.onExit =  boost::bind(onExit, pLicenseState, _1);

   // instruct the license manager to acquire a lease on a floating license 
   std::vector<std::string> params;
   params.push_back("acquire-lease");

   supervisor.runProgram(licenseManagerPath.stem(), params, options, cb);
}

} // namespace activation
} // namespace server
} // namespace rstudio
