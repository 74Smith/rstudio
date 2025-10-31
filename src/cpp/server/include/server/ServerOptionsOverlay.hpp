/*
 * ServerOptionsOverlay.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SERVER_OPTIONS_OVERLAY_HPP
#define SERVER_OPTIONS_OVERLAY_HPP

#include <string>

#include <server/ServerOptions.hpp>

#include <core/r_util/RSessionContext.hpp>

#include <server/ServerOptionsOverlay.gen.hpp>

namespace rstudio {
namespace core {
   class FilePath;
}
}

namespace rstudio {
namespace server {

core::FilePath getServerPathOption(const std::string& name);

std::string getServerStringOption(const std::string& name);

std::vector<std::string> getServerStringsOption(const std::string& name,
                                                const char delimiter = ',');

bool getServerBoolOption(const std::string& name);

int getServerIntOption(const std::string& name, int defaultValue);

bool isOptionDefault(const std::string& name);

bool isSessionSslEnabled(const bool isVSCode);

bool useSessionSslAutoCert();

std::string getSessionSslCertAuthority();

std::string getSessionSslVerifyAddress();

bool loadBalanceWorkspaces();

std::string getDefaultInitContainerImageName();

std::string getDefaultInitContainerImageTag();

bool usePamSessions();

} // namespace server
} // namespace rstuido

#endif // SERVER_OPTIONS_OVERLAY_HPP

