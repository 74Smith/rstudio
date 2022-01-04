/*
 * LicenseManager.hpp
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

#ifndef CORE_LICENSE_MANAGER_HPP
#define CORE_LICENSE_MANAGER_HPP

#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace core {
namespace activation {

enum LicenseMode
{
   LICENSE_UNKNOWN = 0, // licensing mode not known

   // LICENSE_LOCAL deprecated for RDP in v1.4-juliet-rose
   LICENSE_LOCAL, // activated with license key, may be expired
   LICENSE_LOCAL_FILE, // license-file

   // LICENSE_REMOTE_* are deprecated for RDP in v1.4-juliet-rose
   LICENSE_REMOTE, // manually configured license-server
   LICENSE_REMOTE_ENV, // license-server configured via environment variable
   LICENSE_REMOTE_AUTO, // auto-detected license-server

   LICENSE_TRIAL, // free trial, may be expired
   LICENSE_MAX
};

// Info needed to talk to license-manager
struct LicenseManager
{
   LicenseManager() : mode(LICENSE_UNKNOWN)
   {
   }

   FilePath licenseManagerPath;
   LicenseMode mode = LICENSE_UNKNOWN;
   bool userspace_ = false;
};

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_LICENSE_MANAGER_HPP
