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

bool stderrIsTerminal()
{
   return core::system::stderrIsTerminal();
}

} // namespace activation
} // namespace rstudio
