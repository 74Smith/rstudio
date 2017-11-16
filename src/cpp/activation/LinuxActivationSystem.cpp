/*
 * LinuxActivationSystem.cpp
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

#include "ActivationSystem.hpp"

#include <core/system/PosixSystem.hpp>

#include <csignal>
#include <sys/prctl.h>

namespace rstudio {
namespace activation {

int setDeathSignal()
{
   return ::prctl(PR_SET_PDEATHSIG, SIGHUP);
}

bool effectiveUserIsRoot()
{
   return core::system::effectiveUserIsRoot();
}

PLATFORM_STR utf8ToPlatform(const std::string& value,
                            const std::string& /*context*/)
{
   return value;
}

std::string platformToUtf8(const PLATFORM_STR& value)
{
   return value;
}

} // namespace activation
} // namespace rstudio
