/*
 * LinuxActivationSystem.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#include "ActivationSystem.hpp"

#include <signal.h>
#include <sys/prctl.h>

namespace rstudio {
namespace activation {

int setDeathSignal()
{
   return ::prctl(PR_SET_PDEATHSIG, SIGHUP);
}

} // namespace activation
} // namespace rstudio
