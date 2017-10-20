/*
 * ActivationLocal.cpp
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

#include "ActivationLocal.hpp"
#include "ActivationHelpers.hpp"

#include <core/activation/Activation.hpp>
#include <core/system/Process.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace core {
namespace activation {

// update the license state
bool updateLicenseState(const LicenseManager& licenseManager,
                        thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   std::vector<std::string> args;
   core::system::ProcessResult result;
   Error error = activation::runLicenseManagerCommand(licenseManager, "verify", args, true, &result);
   if (error)
   {
      LOG_ERROR(error);
      pLicenseState->set(LicenseState::expired());
   }
   else
   {
      pLicenseState->set(parseLicenseState(result.stdOut));
   }

   // for scheduler to indicate that we want to get called again
   return true;
}

core::Error initialize(const LicenseManager& licenseManager, bool userspace)
{
   std::vector<std::string> args;
   if (userspace)
      args.push_back("--userspace");
   core::system::ProcessResult result;
   Error error = activation::runLicenseManagerCommand(licenseManager, "initialize", args, true, &result);
   if (error)
   {
      return error;
   }
   return Success();
}

} // namespace activation
} // namespace core
} // namespace rstudio
