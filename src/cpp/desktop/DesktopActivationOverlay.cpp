/*
 * DesktopActivationOverlay.cpp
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

#include "DesktopActivationOverlay.hpp"

#include <QApplication>

#include <core/activation/Activation.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>

#include "DesktopUtils.hpp"
#include "DesktopOptions.hpp"

#include "pro/DesktopUtilsPro.hpp"
#include "pro/DesktopLicenseDialogPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {
namespace activation {

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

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
   return core::activation::allowProductUsage(kGracePeriodDays);
}

std::string DesktopActivation::currentLicenseStateMessage()
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays);
}

std::string DesktopActivation::licenseStatus()
{
   return core::activation::licenseStatus(licenseManager_);
}

void DesktopActivation::getInitialLicense(const QStringList& arguments,
                                          const core::FilePath& installPath,
                                          bool devMode)
{
   getInitialLicenseImpl(arguments, installPath, devMode);
}

void DesktopActivation::showLicenseDialog()
{
   if (!desktop::options().runDiagnostics())
      desktop::activation::showLicenseDialog();
}

// Private implementation below here to simplify merging with Open Source
/////////////////////////////////////////////////////////////////////////

void DesktopActivation::getInitialLicenseImpl(const QStringList& arguments,
                                              const core::FilePath& installPath,
                                              bool devMode)
{
   desktop::optionsPro().initFromCommandLine(arguments);

   licenseManager_.licenseManagerPath = desktop::pro::findLicenseManagerPath(installPath, devMode);
   if (!licenseManager_.licenseManagerPath.exists())
   {
      core::activation::setLicenseExpired();
      emitLaunchError(QString::fromUtf8("Required product component not found."));
      return;
   }

   if (desktop::optionsPro().getFirstRun())
   {
      // invoke "license-manager initialize --userspace"
      Error error = rstudio::core::activation::initialize(licenseManager_, true /*userspace*/);
      if (error)
      {
         LOG_ERROR(error);
         core::activation::setLicenseExpired();
         emitLaunchError(QString::fromUtf8("Unable to initialize license system."));
         return;
      }
      desktop::optionsPro().setFirstRun(false);
   }

   licenseManager_.proxy = desktop::optionsPro().getLicenseProxy();
   licenseManager_.mode = desktop::optionsPro().getLicenseMode();

   if (desktop::optionsPro().editLicense())
   {
      if (!desktop::options().runDiagnostics())
         desktop::activation::showLicenseDialog();
   }

   desktop::pro::setLicenseManagerFromEnvironment(&licenseManager_);
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN ||
      (licenseManager_.mode == core::activation::LICENSE_REMOTE &&
         licenseManager_.licenseServer.empty()))
   {
      // TODO (gary) attempt licensing server autodiscover
      // probably want some modal progress UI with cancel option
      // if successful save in licenseManager_.licenseServer, set licenseManager_.mode
      // to LICENSE_REMOTE, and update user licensemode preference
   }

   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN ||
         licenseManager_.mode == core::activation::LICENSE_LOCAL)
   {
      // Default to local license mode if not previously configured or discovery failed
      licenseManager_.mode = core::activation::LICENSE_LOCAL;
      desktop::optionsPro().setLicenseMode(licenseManager_.mode);

      localLicense_.reset(new pro::DesktopLocalLicense());
      localLicense_->acquireLicense(licenseManager_);
   }
   else if (licenseManager_.mode == core::activation::LICENSE_REMOTE)
   {
      // acquire our initial lease on the floating license
      remoteLicense_.reset(new pro::DesktopRemoteLicense());
      remoteLicense_->acquireLicense(licenseManager_);
   }
   else
   {
      core::activation::setLicenseExpired();
      emitLaunchError(QString::fromUtf8("Unsupported license type."));
      return;
   }
}

void DesktopActivation::emitLicenseLostSignal()
{
   emit licenseLost(QString::fromUtf8(currentLicenseStateMessage().c_str()));
}

void DesktopActivation::emitLaunchFirstSession()
{
   emit launchFirstSession();
}

void DesktopActivation::emitLaunchError(QString message)
{
   emit launchError(message);
}

} // namespace activation
} // namespace desktop
} // namespace rstudio
