/*
 * DesktopWinOptionsPro.hpp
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

#ifndef DESKTOP_WIN_OPTIONS_PRO_HPP
#define DESKTOP_WIN_OPTIONS_PRO_HPP
#ifdef _WIN32

#include <string>

namespace rstudio {
namespace desktop {

void readLicenseRegistry(std::string* pLicenseProxy, std::string* pLicenseServer);

} // namespace desktop
} // namespace rstudio

#endif // _WIN32
#endif // DESKTOP_WIN_OPTIONS_PRO_HPP

