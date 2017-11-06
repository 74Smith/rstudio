/*
 * AppleActivationSystem.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#include "ActivationSystem.hpp"

#include <core/system/PosixSystem.hpp>

namespace rstudio {
namespace activation {

int setDeathSignal()
{
   // TODO (gary) implement for Mac
   return -1;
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
