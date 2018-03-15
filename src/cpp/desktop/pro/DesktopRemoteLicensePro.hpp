/*
 * DesktopRemoteLicensePro.hpp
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

#ifndef DESKTOP_REMOTE_LICENSE_PRO_HPP
#define DESKTOP_REMOTE_LICENSE_PRO_HPP

#include <QMessageBox>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QElapsedTimer>

#include <core/system/Process.hpp>

#include "pro/DesktopLicensePro.hpp"
#include "pro/DesktopLeaseDialogPro.hpp"

namespace rstudio {
namespace core {
   class Error;

namespace activation {
   struct LicenseManager;
}
}
}

namespace rstudio {
namespace desktop {

/**
 * RemoteLicense class deals with floating licenses. Obtains an initial license
 * from license-manager then keeps it running and watches for changes in license state.
 *
 * The acquireLicense call can take time due to network conditions, etc., so it will
 * be performed asynchronously (requiring the main Qt event loop to be operating).
 *
 * If a response isn't received after a brief period of time, a dialog is displayed so user
 * knows what's up, and gives them opportunity to cancel or bring up the license-management
 * dialog if they get tired of waiting. This dialog goes away once a response is received.
 */
class RemoteLicense final : public License
{
   Q_OBJECT

public:
   RemoteLicense() = default;
   ~RemoteLicense() override;

   void acquireLicense() override;

   // Release license, if any, and close the license-manager process
   void releaseLicense();

public Q_SLOTS:
   // callbacks from license-manager process
   void onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus);
   void onReadyReadStdOut();
   void onReadyReadStdErr();

   // make initial request for a lease
   void onCheckForInitialLeaseResponse();

   // keep trying to get the initial lease
   void onKeepCheckingForLease();

   // see if we still have a lease
   void onCheckLicense();

Q_SIGNALS:
   void checkForInitialLeaseResponse();

private:
   core::Error runLicenseManager(
      const std::string& exe,
      const std::vector<std::string>& args,
      const core::system::ProcessOptions& options,
      const core::system::ProcessCallbacks& cb);

   void reacquireLease();
   void showWaitDialog();
   bool haveWaitDialog() const;
   void dismissWaitDialog();

private:
   std::unique_ptr<QProcess> pLicenseManagerProcess_;
   QTimer checkInitialLicenseTimer_;
   QTimer recheckLicenseTimer_;
   core::system::ProcessCallbacks cb_;
   QElapsedTimer startLeaseAcquisitionTimer_;
   bool closing_ = false;
   std::unique_ptr<LeaseDialog> pLeaseWaitDialog_;
#ifdef Q_OS_WIN
   HANDLE hReleaseEvent_ = nullptr;
#endif
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_REMOTE_LICENSE_PRO_HPP
