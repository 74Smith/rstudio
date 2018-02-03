/*
 * DesktopUtilsPro.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#include "DesktopUtilsPro.hpp"

#include <boost/algorithm/string/trim.hpp>

#include <core/Error.hpp>
#include <core/activation/LicenseManager.hpp>
#include <core/system/Environment.hpp>
#include <core/activation/Activation.hpp>

#include "DesktopUtils.hpp"
#include "DesktopOptions.hpp"
#include "DesktopActivationOverlay.hpp"
#include "pro/DesktopOptionsPro.hpp"
#include "pro/DesktopLicenseCommandPro.hpp"

namespace rstudio {
namespace desktop {

using namespace rstudio::core;

int timerValueMS(int hours, int minutes, int seconds)
{
   return (hours * 60 * 60 * 1000) + (minutes * 60 * 1000) + (seconds * 1000);
}

FilePath findLicenseManagerPath(const core::FilePath& installPath, bool devMode)
{
   FilePath activationPath;

   if (devMode)
   {
      FilePath currentPath = FilePath::safeCurrentPath(installPath);
      activationPath = currentPath.complete("activation/license-manager");
   }

   if (activationPath.empty())
   {
      // check for running in a bundle
      if (installPath.complete("Info.plist").exists())
      {
         activationPath = installPath.complete("MacOS/license-manager");
      }
      else
      {
         activationPath = installPath.complete("bin/license-manager");
      }
   }
   core::system::fixupExecutablePath(&activationPath);
   return activationPath;
}

void setProxy(core::activation::LicenseManager* pLicenseManager)
{
   // proxy set via environment variable overrides existing setting
   std::string proxy = system::getenv("RSTUDIO_PRO_LICENSE_PROXY");
   boost::algorithm::trim(proxy);
   if (!proxy.empty())
   {
      desktop::optionsPro().setLicenseProxy(proxy);
   }
   pLicenseManager->proxy = desktop::optionsPro().getLicenseProxy();
}

Error getSavedLicenseServer(
      const QString& title,
      const QString& message,
      std::function<void(const std::string& server)> gotServer,
      std::function<void()> cancelled)
{
   QStringList args;
   Error error = desktop::activation().getLicenseInvoker()->runCommand(
         nullptr, QString::fromUtf8("status-remote"), args, title, message,
         [gotServer](const std::string& result) {
            std::string server; 
            json::Object json;
            Error error = DesktopLicenseCommand::parseJsonResponse(result, &json);
            if (error)
            {
               gotServer(server);
               return;
            }

            json::readObject(json, "license-server", &server);
            boost::algorithm::trim(server);
            if (server == "<unknown>")
            {
               server.clear();
            }
            gotServer(server);
         },
         [cancelled]() {
            cancelled();
         });
   if (error)
   {
      return error;
   }
   return Success();
}

} // namespace desktop
} // namespace rstudio
