/*
 * DesktopUtilsPro.hpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#ifndef DESKTOP_UTILS_PRO_HPP
#define DESKTOP_UTILS_PRO_HPP

#include <string>
#include <core/FilePath.hpp>

namespace rstudio {
namespace core {
namespace activation {
   struct LicenseManager;
}
}
}

namespace rstudio {
namespace desktop {

int timerValueMS(int hours, int minutes, int seconds);
core::FilePath findLicenseManagerPath(const core::FilePath& installPath, bool devMode);
void setProxyFromEnvironment(core::activation::LicenseManager* pLicenseManager);
void setLicenseManagerFromEnvironment(core::activation::LicenseManager* pLicenseManager);

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_UTILS_PRO_HPP
