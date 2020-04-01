/*
 * DesktopLocalLicensePro.cpp
 *
 * Copyright (C) 2009-20 by RStudio, PBC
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
#include <boost/thread.hpp>

#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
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

void LocalLicense::acquireLicense()
{
   updateLicenseState();

   if (!activation().allowProductUsage())
   {
      activation().showLicenseDialog(true/*showQuitButton*/);
      return;
   }

   connect(&updateLicenseTimer_, &QTimer::timeout,
           this, &LocalLicense::onUpdateLicenseState);
   updateLicenseTimer_.start(localRefreshIntervalMS());
   if (!activation().getLicenseEngine().getMainWindow())
   {
      // no main window yet, so create it
      activation().emitLaunchFirstSession();
   }
   else
   {
      // inform main window that the license state may have changed (e.g. we potentially
      // went from a state where a warning bar was shown, to not needing the warning bar, or
      // in rare cases, the message changed)
      activation().emitUpdateLicenseWarningBarSignal(
               QString::fromStdString(activation().currentLicenseStateMessage()));
   }
}

void LocalLicense::onUpdateLicenseState()
{
   updateLicenseState();
   if (activation().allowProductUsage())
      return;

   updateLicenseTimer_.stop();

   // Try to silently deal with cases where: (1) computer was suspended in the middle of
   // previous updateLicenseState(), allowing the license result metadata to expire before
   // checking it or (2) having several sessions running when system was suspended caused
   // unexplained licensing errors upon resume that cleared up when retried after a delay.
   // See https://github.com/rstudio/rstudio-pro/issues/677.
   for (int retryAttempt = 1; retryAttempt <= 5; retryAttempt++)
   {
      updateLicenseState();
      if (activation().allowProductUsage())
      {
         updateLicenseTimer_.start(localRefreshIntervalMS());
         return;
      }
      boost::this_thread::sleep_for(boost::chrono::milliseconds(retryAttempt * 50));
   }

   // Give user an opportunity to try again in case this is an intermittent licensing error
   // that didn't resolve during the silent retries.
   while (showYesNoDialog(
         QMessageBox::Question,
         activation().getLicenseEngine().getMainWindow(),
         tr("License Not Found"),
         tr("Unable to find a valid RStudio license. Try again?"),
         tr(""),
         true))
   {
      updateLicenseState();
      if (activation().allowProductUsage())
      {
         updateLicenseTimer_.start(localRefreshIntervalMS());
         return;
      }
   }

   // License was lost while using the product. We give an error message and then the
   // application is exited. Upon restart, the user will have the option to manage the
   // license. This should be a rare occurrence.
   activation().emitLicenseLostSignal();
}

bool LocalLicense::updateLicenseState()
{
   return core::activation::updateLicenseState(activation().getLicenseEngine().getLicenseManager());
}

} // namespace desktop
} // namespace rstudio
