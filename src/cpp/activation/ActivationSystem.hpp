/*
 * ActivationSystem.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_SYSTEM_HPP
#define ACTIVATION_SYSTEM_HPP

#include <core/StringUtils.hpp>

namespace rstudio {
namespace activation {

#ifndef _WIN32
   typedef int32_t HRESULT;
   typedef unsigned int uint32_t;
   typedef char PLATFORM_CHAR;
   typedef std::string PLATFORM_STR;
#else
   typedef wchar_t PLATFORM_CHAR;
   typedef std::wstring PLATFORM_STR;
#endif

// Send us SIGHUP when the parent process dies.
// Returns 0 on success, -1 on failure.
int setDeathSignal();

bool effectiveUserIsRoot();
bool stderrIsTerminal();

// Use "PLATFORM" variations when dealing with licensing APIs which use
// wstring/wchar_t on Windows, but utf8 on other platforms.
PLATFORM_STR utf8ToPlatform(const std::string& value,
                            const std::string& context = std::string())
{
#if _WIN32
   return core::string_utils::utf8ToWide(value, context);
#else
   return value;
#endif
}

std::string platformToUtf8(const PLATFORM_STR& value)
{
#if _WIN32
   return core::string_utils::wideToUtf8(value);
#else
   return value;
#endif
}

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_SYSTEM_HPP

