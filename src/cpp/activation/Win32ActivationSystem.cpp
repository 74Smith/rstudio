/*
 * Win32ActivationSystem.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#include "ActivationSystem.hpp"

namespace rstudio {
namespace activation {

int setDeathSignal()
{
   // TODO (gary) implement for Win32
   return -1;
}

bool effectiveUserIsRoot()
{
   // TODO (gary) implement for Win32
   return false;
}

bool stderrIsTerminal()
{
   // TODO (gary) implement for Win32
   return false;
}

PLATFORM_STR utf8ToPlatform(const std::string& value,
                            const std::string& context)
{
   return core::string_utils::utf8ToWide(value, context);
}

std::string platformToUtf8(const PLATFORM_STR& value);
{
   return core::string_utils::wideToUtf8(value);
}

} // namespace activation
} // namespace rstudio
