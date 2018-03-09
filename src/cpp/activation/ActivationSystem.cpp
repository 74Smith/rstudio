/*
 * ActivationSystem.cpp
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

#include "ActivationVerifyConfig.hpp"
#include <core/system/System.hpp>

#include <limelm/TurboActivate.h>

namespace rstudio {
namespace activation {

uint32_t licensingMode()
{
   return verifyConfig().userspace() ? TA_USER :  TA_SYSTEM;
}

bool effectiveUserHasSufficientPriv()
{
   return verifyConfig().userspace() || core::system::effectiveUserIsRoot();
}

} // namespace activation
} // namespace rstudio
