/*
 * SessionCRANOverlay.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "SessionCRANOverlay.hpp"
#include "SessionPackageRepo.hpp"

#include <core/system/Environment.hpp>

#include <session/SessionConstants.hpp>

namespace rstudio {
namespace session {
namespace overlay {

static constexpr const char* kDefaultCRANMirror = "https://cran.rstudio.com/";

std::string getDefaultCRANMirror()
{
   // If we're in desktop mode, default to CRAN
   if (core::system::getenv(kRStudioProgramMode) == kSessionProgramModeDesktop)
   {
      return kDefaultCRANMirror;
   }

   return getP3MBinaryPackageRepo();
}

std::string mapCRANMirrorUrl(const std::string& cranMirror)
{
   // If we're in desktop mode, we don't need to do any further processing
   if (core::system::getenv(kRStudioProgramMode) == kSessionProgramModeDesktop)
   {
      return cranMirror;
   }

   // The current User Prefs default is set to CRAN in order to accommodate OS
   // Server and RStudio Desktop. Detect this default case, and instead map it
   // to P3M for Workbench sessions
   if (cranMirror == kDefaultCRANMirror)
   {
      return getP3MBinaryPackageRepo();
   }

   return cranMirror;
}

} // namespace overlay
} // namespace session
} // namespace rstudio
