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

#include <core/activation/Activation.hpp>
#include "ActivationLocal.hpp"

#include <boost/algorithm/string/trim.hpp>

#include <core/system/Process.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace core {
namespace activation {

// update the license state
bool updateLicenseState(const LicenseManager& licenseManager,
                        thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   // add args
   std::vector<std::string> args;
   args.push_back("verify");
   if (!licenseManager.proxy.empty())
   {
      std::string proxyOpt = "--proxy=";
      proxyOpt += licenseManager.proxy;
      args.push_back(proxyOpt);
   }
   
   core::system::ProcessOptions options;
   
#ifdef _WIN32
   options.createNewConsole = true;
#endif

   // execute command
   core::system::ProcessResult result;
   Error error = core::system::runProgram(licenseManager.licenseManagerPath.absolutePath(),
                                          args,
                                          "",
                                          options,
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

bool initialize(const LicenseManager& licenseManager, bool userspace)
{
   // add args
   std::vector<std::string> args;
   args.push_back("initialize");
   if (userspace)
      args.push_back("--userspace");
   if (!licenseManager.proxy.empty())
   {
      std::string proxyOpt = "--proxy=";
      proxyOpt += licenseManager.proxy;
      args.push_back(proxyOpt);
   }
   
   core::system::ProcessOptions options;
   
#ifdef _WIN32
   options.createNewConsole = true;
#endif

   // execute command
   core::system::ProcessResult result;
   Error error = core::system::runProgram(licenseManager.licenseManagerPath.absolutePath(),
                                          args,
                                          "",
                                          options,
                                          &result);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Error running license manager: " + result.stdErr);
      return false;
   }
   else
   {
      std::string stdErr = boost::algorithm::trim_copy(result.stdErr);
      if (!stdErr.empty())
         LOG_WARNING_MESSAGE(stdErr);
   }

   return true;
}

} // namespace activation
} // namespace core
} // namespace rstudio
