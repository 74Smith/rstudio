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
int status();
int activate(const std::string& key);
int activateOffline(const std::string& key);
int deactivate();
int deactivateOffline();
int extendEvaluation(const std::string& key);
int extendEvaluationOffline(const std::string& key);

} // namespace activation

#endif // ACTIVATION_COMMANDS_HPP

