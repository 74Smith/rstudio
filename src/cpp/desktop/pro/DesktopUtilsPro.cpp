/*
 * DesktopUtilsPro.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include <QApplication>

#include <boost/algorithm/string/trim.hpp>

#include <core/Log.hpp>
#include <core/system/Environment.hpp>
#include <core/activation/Activation.hpp>

#include "DesktopUtils.hpp"
#include "DesktopOptionsPro.hpp"
#include "DesktopActivationOverlay.hpp"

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
      activationPath = currentPath.complete("src/cpp/activation/license-manager");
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

void configureProxy(core::activation::LicenseManager* pLicenseManager, bool* pSetByAdmin)
{
   // proxy set via config file or command-line overrides user setting
   if (desktop::optionsPro().adminLicenseProxy())
   {
      std::string proxy = desktop::optionsPro().getLicenseProxy();
      *pSetByAdmin = true;
      desktop::optionsPro().setLicenseProxy(proxy);
   }
   else
   {
      *pSetByAdmin = false;
   }
   pLicenseManager->proxy = desktop::optionsPro().getLicenseProxy();
}

void preventAppQuitOnLastWindowClosed()
{
   if (!activation().getLicenseEngine().getMainWindow())
      qApp->setQuitOnLastWindowClosed(false);
}

} // namespace desktop
} // namespace rstudio
