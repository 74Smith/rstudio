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

#include <QMessageBox>
#include <QPushButton>

#include <core/Error.hpp>
#include <core/activation/LicenseManager.hpp>
#include <core/system/Environment.hpp>
#include <core/activation/Activation.hpp>

#include "DesktopUtils.hpp"
#include "DesktopOptions.hpp"
#include "pro/DesktopOptionsPro.hpp"

namespace rstudio {
namespace desktop {
namespace pro {

using namespace rstudio::core;

void showErrorMsg(const std::string& message)
{
   LOG_ERROR_MESSAGE(message);
   if (desktop::options().runDiagnostics())
      return;

   QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                        QString::fromUtf8("RStudio Pro"),
                        QString::fromUtf8(message.c_str()));
   errorMsg.addButton(new QPushButton(QString::fromUtf8("Close")),
                      QMessageBox::AcceptRole);
   errorMsg.exec();
}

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

void setLicenseManagerFromEnvironment(core::activation::LicenseManager* pLicenseManager)
{
   // once license mode is known, we no longer pay attention to these
   // environment variables; they are intended as an optional first-time
   // configuration technique
   if (pLicenseManager->mode == core::activation::LICENSE_UNKNOWN)
   {
      // If license mode hasn't been set, set from optional environment variables. These could
      // be pushed by a system-management tool.
      std::string initialMode = core::system::getenv("RSTUDIO_PRO_LICENSE_MODE");
      if (initialMode == "local")
      {
         pLicenseManager->mode = core::activation::LICENSE_LOCAL;
      }
      else if (initialMode == "remote")
      {
         // must also supply URL of license-server
         pLicenseManager->licenseServer = core::system::getenv("RSTUDIO_PRO_LICENSE_SERVER");
         if (!pLicenseManager->licenseServer.empty())
         {
            Error error = rstudio::core::activation::setLicenseServer(*pLicenseManager);
            if (error)
            {
               LOG_ERROR(error);
            }
            else
            {
               pLicenseManager->mode = core::activation::LICENSE_REMOTE;
            }
         }
      }
      else
      {
         LOG_ERROR_MESSAGE("Ignoring unknown RSTUDIO_PRO_LICENSE_MODE environment value");
      }

      if (pLicenseManager->mode != core::activation::LICENSE_UNKNOWN)
      {
         desktop::optionsPro().setLicenseMode(pLicenseManager->mode);
      }

      pLicenseManager->proxy = core::system::getenv("RSTUDIO_PRO_LICENSE_PROXY");
      desktop::optionsPro().setLicenseProxy(pLicenseManager->proxy);
   }
}


} // namespace pro
} // namespace desktop
} // namespace rstudio
