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

#include <QString>

#include <string>
#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>
#include "pro/DesktopLicenseCommandPro.hpp"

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


// Configure the LicenseManager with the current proxy setting. If the setting was made
// by the administrator (e.g. via an environment variable) sets pSetByAdmin to true.
void configureProxy(core::activation::LicenseManager* pLicenseManager, bool* pSetByAdmin);

// Qt will quit the application after the last window is closed; normally, we want that
// to only apply to the main window.
//
// If a messagebox or dialog might be shown before the main window, call this before showing it.
// If the main window is already showing, then this is a no-op.
void preventAppQuitOnLastWindowClosed();

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_UTILS_PRO_HPP
