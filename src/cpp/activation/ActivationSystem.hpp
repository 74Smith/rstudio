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

// Does user have sufficient priviledges to invoke licensing APIs?
bool effectiveUserHasSufficientPriv();

// TA_USER or TA_SYSTEM licensing mode?
uint32_t licensingMode();

// Desktop vs server product
bool isDesktopProduct();

// Use "PLATFORM" variations when dealing with licensing APIs which use
// wstring/wchar_t on Windows, but utf8 on other platforms.
PLATFORM_STR utf8ToPlatform(const std::string& value,
                            const std::string& context = std::string());

std::string platformToUtf8(const PLATFORM_STR& value);

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_SYSTEM_HPP
