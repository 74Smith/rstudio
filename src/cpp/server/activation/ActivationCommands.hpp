/*
 * ActivationCommands.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_COMMANDS_HPP
#define ACTIVATION_COMMANDS_HPP

#include <string>

namespace activation {

void setProxy(const std::string& proxy);

int initialize();
int verify();
int status();
int extendEvaluation(const std::string& key);
int activate(const std::string& key);
int activateOfflineRequest(const std::string& key);
int activateOffline(const std::string& file);
int deactivate();
int deactivateOffline();

} // namespace activation

#endif // ACTIVATION_COMMANDS_HPP

