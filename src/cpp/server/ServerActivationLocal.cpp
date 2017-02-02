/*
 * ServerActivationLocal.cpp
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
#include "ServerActivationLocal.hpp"

#include <boost/algorithm/string/trim.hpp>

#include <core/system/Process.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace activation {

// update the license state
bool updateLicenseState(thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   // build command
   FilePath licenseManagerPath = getServerPathOption(kServerLicenseManagerPath);

   // if the license manager doesn't exist then we are unlicensed
   if (!licenseManagerPath.exists())
   {
      pLicenseState->set(LicenseState::expired());
      return true; // keep running this command periodically
   }

   // add args
   std::vector<std::string> args;
   args.push_back("verify");

   // execute command
   core::system::ProcessResult result;
   Error error = core::system::runProgram(licenseManagerPath.absolutePath(),
                                          args,
                                          "",
                                          core::system::ProcessOptions(),
                                          &result);
   if (error)
   {
      LOG_ERROR(error);
      pLicenseState->set(LicenseState::expired());
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Error running license manager: " + result.stdErr);
      pLicenseState->set(LicenseState::expired());
   }
   else
   {
      std::string stdErr = boost::algorithm::trim_copy(result.stdErr);
      if (!stdErr.empty())
         LOG_WARNING_MESSAGE(stdErr);

      pLicenseState->set(parseLicenseState(result.stdOut));
   }

   // for scheduler to indicate that we want to get called again
   return true;
}

} // namespace activation
} // namespace server
} // namespace rstudio
