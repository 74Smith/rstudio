/*
 * Win32ActivationSystem.cpp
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

#include "ActivationSystem.hpp"

namespace rstudio {
namespace activation {

int setDeathSignal()
{
   // On WIN32, we rely on the license-manager being part of the same
   // job object as the parent process. This is done transparently via
   // core::system::initHook() at start of main for desktop.exe. That
   // in turn invokes initJobObject.
   return 0;
}

PLATFORM_STR utf8ToPlatform(const std::string& value,
                            const std::string& context)
{
   return core::string_utils::utf8ToWide(value, context);
}

std::string platformToUtf8(const PLATFORM_STR& value)
{
   return core::string_utils::wideToUtf8(value);
}

} // namespace activation
} // namespace rstudio
