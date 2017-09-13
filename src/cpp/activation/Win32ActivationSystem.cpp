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

} // namespace activation
} // namespace rstudio
