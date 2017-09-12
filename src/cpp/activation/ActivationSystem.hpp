/*
 * ActivationSystem.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_SYSTEM_HPP
#define ACTIVATION_SYSTEM_HPP

namespace rstudio {
namespace activation {

// Send us SIGHUP when the parent process dies.
// Returns 0 on success, -1 (and errno set) on failure.
// On Linux, this passes through to ::prctl(PR_SET_PDEATHSIG, SIGHUP).
int setDeathSignal();

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_SYSTEM_HPP

