/*
 * ActivationSystem.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#include "ActivationSystem.hpp"

#include "ActivationVerifyConfig.hpp"

#include <limelm/TurboActivate.h>

namespace rstudio {
namespace activation {

uint32_t licensingMode()
{
   return verifyConfig().userspace() ? TA_USER :  TA_SYSTEM;
}

bool effectiveUserHasSufficientPriv()
{
   return verifyConfig().userspace() ? true : effectiveUserIsRoot();
}

} // namespace activation
} // namespace rstudio
