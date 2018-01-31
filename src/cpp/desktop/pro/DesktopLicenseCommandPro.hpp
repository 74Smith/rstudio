/*
 * DesktopLicenseCommandPro.hpp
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

#ifndef DESKTOP_LICENSE_COMMAND_PRO_HPP
#define DESKTOP_LICENSE_COMMAND_PRO_HPP

#include <QMessageBox>
#include <QObject>
#include <QProcess>
#include <QTimer>

#include <boost/scoped_ptr.hpp>

#include <core/system/Process.hpp>

#include <functional>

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
 * Runs license-manager, waits for completion, and invokes a callback with the response. 
 * Shows a modal dialog with option to cancel after a brief delay (so user can stop a
 * stalled license-manager operation).
 */
class DesktopLicenseCommand : public QObject
{
   Q_OBJECT
public:
   DesktopLicenseCommand();
   
   core::Error runCommand(const core::activation::LicenseManager& licenseManager,
                          const std::string& command,
                          const std::vector<std::string>& args,
                          const std::string& title,
                          const std::string& message,
                          std::function<void(const std::string&)> onDone,
                          std::function<void()> onCancel);

public Q_SLOTS:
   void onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus);
   void onReadyReadStdOut();
   void onReadyReadStdErr();
   void onStalled();
   void onWaitingDialogFinished(int result);

Q_SIGNALS:
   void checkForStalled();

private:
   core::Error runLicenseManager(
      const std::string& exe,
      const std::vector<std::string>& args,
      const core::system::ProcessOptions& options,
      const core::system::ProcessCallbacks& cb);

private:
   core::activation::LicenseManager licenseManager_;
   std::string title_;
   std::string message_;
   std::function<void(const std::string&)> onDone_;
   std::function<void()> onCancel_;
   QProcess licenseManagerProcess_;
   QTimer stalledTimer_;
   boost::scoped_ptr<QMessageBox> pWaitingMsgBox_;
   std::string response_;
   bool commandFinished_ = false;
   bool cancel_ = false;
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_LICENSE_COMMAND_PRO_HPP
