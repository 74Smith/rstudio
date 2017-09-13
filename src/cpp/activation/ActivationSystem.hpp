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
// Returns 0 on success, -1 on failure.
int setDeathSignal();

bool effectiveUserIsRoot();
bool stderrIsTerminal();

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_SYSTEM_HPP

