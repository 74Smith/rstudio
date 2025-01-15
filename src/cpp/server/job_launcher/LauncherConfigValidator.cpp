/*
 * LauncherConfigValidator.hpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <server/job_launcher/LauncherConfigValidator.hpp>

#include "LauncherConfig.hpp"

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <core/Log.hpp>
#include <shared_core/Error.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace config {

Error initialize() 
{
   Config& config = getConfig();
   Error error = config.read();
   if (error)
      return error;

   LOG_DEBUG_MESSAGE("Launcher configuration loaded successfully from " + config.configSource());

   std::string serverLauncherAddress = server::getServerStringOption(kLauncherAddress);
   const std::string& launcherAddress = config.address();

   if (serverLauncherAddress == config.address())
   {
      std::string serverLauncherPort = server::getServerStringOption(kLauncherPort);
      const std::string& launcherPort = config.port();
      if (serverLauncherPort != launcherPort)
      {
         return systemError(boost::system::errc::invalid_argument,
                            "'port' in launcher.conf (" +
                            launcherPort +
                            ") does not match '" kLauncherPort "' in rserver.conf (" +
                            serverLauncherPort + ")",
                            ERROR_LOCATION);
      }

      bool serverLauncherUseSsl = server::getServerBoolOption(kLauncherUseSsl);
      bool launcherUseSsl = config.enableSsl();
      if (serverLauncherUseSsl != launcherUseSsl)
      {
         std::string enabled = "enabled", disabled = "disabled";
         return systemError(boost::system::errc::invalid_argument,
                            "'enable-ssl' in launcher.conf (" +
                            (launcherUseSsl ? enabled : disabled) + 
                            ")  does not match '" kLauncherUseSsl "' in rserver.conf (" +
                            (serverLauncherUseSsl ? enabled : disabled) + ")",
                            ERROR_LOCATION);
      }
   }
   else 
   {
      LOG_INFO_MESSAGE("'address' in launcher.conf (" +
                        launcherAddress +
                        ") does not match '" kLauncherAddress "' in rserver.conf (" +
                        serverLauncherAddress + "). If Workbench is configured to communicate with an off-host Launcher instance, this may be expected.");
   }

   return Success();
}

} // namespace config
} // namespace job_launcher
} // namespace rstudio
