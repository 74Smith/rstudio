/*
 * LauncherVersion.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#ifndef LAUNCHER_VERSION_HPP
#define LAUNCHER_VERSION_HPP

namespace rstudio {
namespace job_launcher {
namespace version {

static const int versionMajor = 0;
static const int versionMinor = 1;


static const int kPluginApiVersionMajor = 1;
static const int kPluginApiVersionMinor = 0;
static const int kPluginApiVersionHotfix = 1000;

} // namespace version
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_VERSION_HPP
