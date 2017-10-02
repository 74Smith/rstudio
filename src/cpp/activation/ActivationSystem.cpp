/*
 * ActivationSystem.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#include "ActivationSystem.hpp"

#include <limelm/TurboActivate.h>

namespace rstudio {
namespace activation {

bool isDesktopProduct()
{
#ifdef RSTUDIO_SERVER
   return false;
#else
   return true;
#endif
}

uint32_t licensingMode()
{
   return isDesktopProduct() ? TA_USER : TA_SYSTEM;
}

bool effectiveUserHasSufficientPriv()
{
   return isDesktopProduct() ? true : effectiveUserIsRoot();
}

} // namespace activation
} // namespace rstudio
