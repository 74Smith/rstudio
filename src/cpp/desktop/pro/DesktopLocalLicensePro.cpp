/*
 * DesktopLocalLicensePro.cpp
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

#include "DesktopLocalLicensePro.hpp"

#include <core/activation/Activation.hpp>

#include "DesktopActivationOverlay.hpp"
#include "pro/DesktopUtilsPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

// how often to revalidate local license key
int localRefreshIntervalMS()
{
   return timerValueMS(0 /*hours*/, 0 /*minutes*/, 30 /*seconds*/);
}

} // anonymous namespace

DesktopLocalLicense::DesktopLocalLicense()
{
}

void DesktopLocalLicense::acquireLicense(const core::activation::LicenseManager& licenseManager)
{
   licenseManager_ = licenseManager;
   updateLicenseState();

   if (!activation().allowProductUsage())
   {
      // If we cannot acquire the initial license, give user the option to manage the license or
      // quit. At this stage the main window and session have not loaded, so if the user can
      // resolve the situation here they can proceed to start RStudio.
      activation().showNoLicenseDialog();
      return;
   }

   pUpdateLicenseTimer_.reset(new QTimer());
   connect(pUpdateLicenseTimer_.get(), &QTimer::timeout,
           this, &DesktopLocalLicense::onUpdateLicenseState);
   pUpdateLicenseTimer_->start(localRefreshIntervalMS());
   activation().emitLaunchFirstSession();
}

void DesktopLocalLicense::onUpdateLicenseState()
{
   updateLicenseState();
   if (!activation().allowProductUsage())
   {
      pUpdateLicenseTimer_->stop();
      disconnect(pUpdateLicenseTimer_.get(), &QTimer::timeout,
                 this, &DesktopLocalLicense::onUpdateLicenseState);
      
      // License was lost while using the product. We give an error message and then the
      // application is exited. Upon restart, the user will have the option to manage the
      // license. Overall this will be a rare occurence.
      activation().emitLicenseLostSignal();
   }
}

bool DesktopLocalLicense::updateLicenseState()
{
   return core::activation::updateLicenseState(licenseManager_);
}


} // namespace desktop
} // namespace rstudio
