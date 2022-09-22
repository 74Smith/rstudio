/*
 * DesktopActivationOverlay.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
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

DesktopActivation::DesktopActivation() = default;

bool DesktopActivation::allowProductUsage()
{
   return allowProductUsage(nullptr);
}

std::string DesktopActivation::currentLicenseStateMessage()
{
   return licenseEngine_.currentLicenseStateMessage();
}

std::string DesktopActivation::licenseStatus()
{
   return licenseEngine_.licenseStatus();
}

void DesktopActivation::getInitialLicense(const QStringList& arguments,
                                          const core::FilePath& installPath,
                                          bool devMode)
{
   connect(this, &DesktopActivation::detectLicense,
           &licenseEngine_, &LicenseEngine::detectLicense);

   if (licenseEngine_.locateLicenseManager(arguments, installPath, devMode))
   {
      emit detectLicense();
   }
}

void DesktopActivation::setMainWindow(QWidget* pWidget)
{
   licenseEngine_.setMainWindow(pWidget);
}

void DesktopActivation::showLicenseDialog(bool showQuitButton)
{
   if (!rstudio::desktop::options().runDiagnostics())
      licenseEngine_.showLicenseDialog(showQuitButton);
}

void DesktopActivation::releaseLicense()
{
   licenseEngine_.releaseLicense();
}

QString DesktopActivation::editionName() const
{
   return QString(tr("RStudio Pro"));
}

void DesktopActivation::emitLicenseLostSignal()
{
   emit licenseLost(QString::fromStdString(currentLicenseStateMessage()));
}

void DesktopActivation::emitUpdateLicenseWarningBarSignal(QString message)
{
   emit updateLicenseWarningBar(message);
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

LicenseEngine& DesktopActivation::getLicenseEngine()
{
   return licenseEngine_;
}

bool DesktopActivation::allowProductUsage(activation::LicError* pLicError)
{
   return licenseEngine_.allowProductUsage(pLicError);
}

} // namespace desktop
} // namespace rstudio
