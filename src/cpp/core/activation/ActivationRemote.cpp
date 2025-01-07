/*
 * ActivationRemote.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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
#include <shared_core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/activation/LicenseError.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace core {
namespace activation {

namespace {

void onStderr(const std::string& err,
              LicenseFailureFunction onLicenseFailure)
{
   LOG_ERROR_MESSAGE("License manager error: " + err);

   if (onLicenseFailure)
      onLicenseFailure(systemError(boost::system::errc::protocol_error, err, ERROR_LOCATION));
}

void onStdout(const std::string& output,
              LicenseAcquiredFunction onLicenseAcquired,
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

   if (onLicenseAcquired)
      onLicenseAcquired();
}

void onExit(int exitStatus,
            LicenseFailureFunction onLicenseFailure,
            thread::ThreadsafeValue<LicenseState>* pLicenseState)
{
   // the license manager stays running to keep the license lease alive; when
   // it terminates, we always treat the license as expired
   pLicenseState->set(LicenseState::expired());

   if (exitStatus != 0 && onLicenseFailure)
   {
      onLicenseFailure(systemError(boost::system::errc::protocol_error,
                                   "License manager exited with code " +
                                      safe_convert::numberToString(exitStatus),
                                   ERROR_LOCATION));
   }
}

} // anonymous namespace

void acquireLicense(const FilePath& licenseManagerPath,
                    const std::string& retrySeconds,
                    RunProgramFunction runProgram,
                    LicenseAcquiredFunction onLicenseAcquired,
                    LicenseFailureFunction onLicenseFailure,
                    thread::ThreadsafeValue<LicenseState>* pLicenseState,
                    bool verbose)
{
   core::system::ProcessOptions options;
   options.workingDir = licenseManagerPath.getParent();
#ifndef _WIN32
   options.detachSession = false;
#endif

   core::system::ProcessCallbacks cb;

   // set up callbacks
   cb.onStdout = boost::bind(onStdout, _2, onLicenseAcquired, pLicenseState);
   cb.onStderr = boost::bind(onStderr, _2, onLicenseFailure);
   cb.onExit = boost::bind(onExit, _1, onLicenseFailure, pLicenseState);

   // instruct the license manager to acquire a lease on a floating license
   std::vector<std::string> params;
   if (verbose)
      params.push_back("acquire-lease-verbose");
   else
      params.push_back("acquire-lease");
   if (!retrySeconds.empty())
      params.push_back(retrySeconds);

   auto error = runProgram(licenseManagerPath.getAbsolutePath(), params, options, cb);
   if (error)
   {
      LOG_ERROR(error);
   }
}

} // namespace activation
} // namespace core
} // namespace rstudio
