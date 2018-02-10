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

#include <boost/scoped_ptr.hpp>

#include <core/system/Process.hpp>

#include "DesktopOptionsPro.hpp"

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
class RemoteLicense : public QObject
{
   Q_OBJECT
public:
   RemoteLicense();
   ~RemoteLicense() override;

   void acquireLicense(
         const core::activation::LicenseManager& licenseManager,
         QWidget* pMainWindow);

   void setMainWindow(QWidget* pMainWindow);

public Q_SLOTS:
   void onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus);
   void onReadyReadStdOut();
   void onReadyReadStdErr();
   void onCheckLicense();
   void onCheckForInitialLeaseResponse();
   void onWaitingDialogFinished(int result);

Q_SIGNALS:
   void checkForInitialLeaseResponse();

private:
   core::Error runLicenseManager(
      const std::string& exe,
      const std::vector<std::string>& args,
      const core::system::ProcessOptions& options,
      const core::system::ProcessCallbacks& cb);

private:
   std::unique_ptr<QProcess> pLicenseManagerProcess_;
   QTimer checkInitialLicenseTimer_;
   QTimer recheckLicenseTimer_;
   core::system::ProcessCallbacks cb_;
   QElapsedTimer startLeaseAcquisitionTimer_;
   boost::scoped_ptr<QMessageBox> pWaitingMsgBox_;
   QWidget* pMainWindow_ = nullptr;
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_REMOTE_LICENSE_PRO_HPP
