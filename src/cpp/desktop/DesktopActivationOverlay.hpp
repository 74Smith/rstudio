/*
 * DesktopActivationOverlay.hpp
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

#ifndef DESKTOP_ACTIVATION_HPP
#define DESKTOP_ACTIVATION_HPP

#include <QObject>
#include <QProcess>
#include <QTimer>

#include <core/FilePath.hpp>
#include <core/system/Process.hpp>
#include <core/activation/LicenseManager.hpp>

#include "pro/DesktopLocalLicensePro.hpp"
#include "pro/DesktopRemoteLicensePro.hpp"
#include "pro/DesktopLicenseCommandPro.hpp"

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace desktop {

class DesktopActivation;
DesktopActivation& activation();

class DesktopActivation : public QObject
{
   Q_OBJECT
public:
   DesktopActivation();

   void getInitialLicense(const QStringList& arguments,
                          const core::FilePath& installPath,
                          bool devMode);
   bool allowProductUsage();

   // Description of license state if expired or within certain time window before expiring,
   // otherwise empty string
   std::string currentLicenseStateMessage();

   // Description of license state
   std::string licenseStatus();

   void showLicenseDialog(QWidget* pParent = nullptr);

Q_SIGNALS:
   void licenseLost(QString licenseMessage);
   void launchFirstSession();
   void launchError(QString message, bool showError);

public:
   void emitLicenseLostSignal();
   void emitLaunchFirstSession();
   void emitLaunchError(QString message, bool showError);
   
// Pro-only code below here to simplify merging
/////////////////////////////////////////////////////////////////////////
   
public:
   // Dialog shown when no license is found. Option to quit or manage license.
   void showNoLicenseDialog(QWidget* pParent = nullptr);
   const core::activation::LicenseManager& getLicenseManager() const;
   
   // Utility object for running license-manager commands asynchronously; only one
   // at a time is supported
   std::shared_ptr<DesktopLicenseCommand> getLicenseInvoker();
   
private:
   void detectLicenseSystem(const QStringList& arguments, const core::FilePath& installPath, bool devMode);
   void initializeLicenseSystem();
   void checkForLicenseKey();
   void checkServerAdminConfig();
   void autodetectServer();
   void checkLicenseStatus();

private:
   core::activation::LicenseManager licenseManager_;
   boost::scoped_ptr<DesktopLocalLicense> localLicense_;
   boost::scoped_ptr<DesktopRemoteLicense> remoteLicense_;
   std::shared_ptr<DesktopLicenseCommand> pLicenseInvoker_;
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_ACTIVATION_HPP
