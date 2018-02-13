/*
 * DesktopActivationOverlay.cpp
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

#include "DesktopActivationOverlay.hpp"

#include <QApplication>

#include <core/activation/Activation.hpp>

#include "DesktopUtils.hpp"
#include "DesktopOptions.hpp"

#include "pro/DesktopUtilsPro.hpp"
#include "pro/DesktopLicenseDialogPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

} // anonymous namespace

DesktopActivation& activation()
{
   static DesktopActivation singleton;
   return singleton;
}

DesktopActivation::DesktopActivation()
{
}

bool DesktopActivation::allowProductUsage()
{
   return licenseManager_.allowProductUsage();
}

std::string DesktopActivation::currentLicenseStateMessage()
{
   return licenseManager_.currentLicenseStateMessage();
}

std::string DesktopActivation::licenseStatus()
{
   return licenseManager_.licenseStatus();
}

void DesktopActivation::getInitialLicense(const QStringList& arguments,
                                          const core::FilePath& installPath,
                                          bool devMode)
{
   connect(this, &DesktopActivation::detectLicense,
           &licenseManager_, &LicenseManager::detectLicense);

   if (licenseManager_.locateLicenseManager(arguments, installPath, devMode))
   {
      emit detectLicense();
   }
}

void DesktopActivation::setMainWindow(QWidget* pWidget)
{
   licenseManager_.setMainWindow(pWidget);
}

void DesktopActivation::showLicenseDialog(bool showQuitButton)
{
   if (!rstudio::desktop::options().runDiagnostics())
      licenseManager_.showLicenseDialog(showQuitButton);
}

void DesktopActivation::emitLicenseLostSignal()
{
   emit licenseLost(QString::fromStdString(currentLicenseStateMessage()));
}

void DesktopActivation::emitLaunchFirstSession()
{
   emit launchFirstSession();
}

void DesktopActivation::emitLaunchError(QString message)
{
   core::activation::setLicenseExpired();
   emit launchError(message);
}

void DesktopActivation::emitLaunchError()
{
   emitLaunchError(QString());
}

void DesktopActivation::emitDetectLicense()
{
   emit detectLicense();
}

// Private implementation below here to simplify merging with Open Source
/////////////////////////////////////////////////////////////////////////

LicenseManager& DesktopActivation::getLicenseManager()
{
   return licenseManager_;
}

} // namespace desktop
} // namespace rstudio
