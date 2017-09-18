/*
 * LinuxActivationSystem.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#include "ActivationSystem.hpp"

#include <core/system/PosixSystem.hpp>

#include <signal.h>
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

bool stderrIsTerminal()
{
   return core::system::stderrIsTerminal();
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
