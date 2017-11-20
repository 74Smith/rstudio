/*
 * ActivationRemote.cpp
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

#include "ActivationRemote.hpp"
#include "ActivationHelpers.hpp"

#include <boost/algorithm/string.hpp>
#include <core/StringUtils.hpp>
#include <core/activation/LicenseError.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace core {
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
   state.leaseResponse = true;
   pLicenseState->set(state);
}

void onExit(int /*exitStatus*/,
            thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   // the license manager stays running to keep the license lease alive; when
   // it terminates, we always treat the license as expired
   pLicenseState->set(LicenseState::expired());
}

} // anonymous namespace

void acquireLicense(const FilePath& licenseManagerPath,
                    const std::string& retrySeconds,
                    RunProgramFunction runProgram,
                    thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   core::system::ProcessOptions options;
   options.workingDir = licenseManagerPath.parent();
#ifndef _WIN32
   options.detachSession = false;
#endif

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

   runProgram(licenseManagerPath.stem(), params, options, cb);
}

core::Error setLicenseServer(const LicenseManager& licenseManager)
{
   std::vector<std::string> args;
   args.push_back(licenseManager.licenseServer);
   core::system::ProcessResult result;
   Error error = activation::runLicenseManagerCommand(licenseManager, 
      "license-server", args, true, &result);
   if (error)
   {
      return error;
   }

   std::string output = boost::algorithm::trim_copy(result.stdOut);
   string_utils::convertLineEndings(&output, string_utils::LineEndingNative);

   json::Object statusJson;
   error = validateMessage(output, &statusJson);
   if (error)
      return error;

   int licResult;
   error = json::readObject(statusJson, "result", &licResult);
   if (error)
      return error;

   if (static_cast<LicError>(licResult) != LicError::OK)
   {
      std::stringstream msg;
      msg << "Failed saving license server (" << licenseManager.licenseServer << ") (" << licResult
          << ")";
      return systemError(boost::system::errc::invalid_argument, msg.str(), ERROR_LOCATION);
   }

   return Success();
}

} // namespace activation
} // namespace core
} // namespace rstudio
