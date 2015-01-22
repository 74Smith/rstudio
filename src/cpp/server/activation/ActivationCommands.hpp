/*
 * ActivationCommands.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_COMMANDS_HPP
#define ACTIVATION_COMMANDS_HPP

#include <string>

namespace rstudio {
namespace core {
   class FilePath;
}
}

namespace rstudio {
namespace activation {

bool loadData(const core::FilePath& dataDir);
void setProxy(const std::string& proxy);

int initialize();
int verify();
int status(bool offline = false);
int extendEvaluation(const std::string& key, bool offline);
int activate(const std::string& key);
int activateOfflineRequest(const std::string& key);
int activateOffline(const std::string& file);
int deactivate();
int deactivateOffline();

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_COMMANDS_HPP

