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
#include <functional>

#include <core/system/Process.hpp>
#include <core/json/Json.hpp>

#include "DesktopOptionsPro.hpp"

namespace rstudio {
namespace core {
   class Error;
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
   ~DesktopLicenseCommand() override;
   
   core::Error runCommand(QWidget* pParent,
                          const QString& command,
                          const QStringList& args,
                          const QString& title,
                          const QString& message,
                          std::function<void(const std::string&)> onDone,
                          std::function<void()> onCancel);

   bool isRunning() const; // license-manager still running?
   
   // kill license-manager, take down ui if visible, don't fire callbacks; safe to call even if
   // not currently running a command or showing ui
   void abort();
   
   // parse a string into JSON; returns error if not valid JSON
   static core::Error parseJsonResponse(const std::string& response, core::json::Object* pJsonObject);

   // Check success/failure of a license-manager call, showing error dialog if unsuccessful
   // for any reason (either malformed response or non-zero response code).
   static bool commandSucceeded(
         QWidget* pParent, // parent widget of error dialog, can be nullptr
         const std::string& response, // string returned from license-manager command
         const QString& title, // title of error dialog
         const QString& message); // message to include with error details

public Q_SLOTS:
   void onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus);
   void onReadyReadStdOut();
   void onReadyReadStdErr();
   void onStalled();
   void onWaitingDialogFinished(int result);

Q_SIGNALS:
   void checkForStalled();

private:
   QWidget* pParentWidget_ = nullptr;
   QString title_;
   QString message_;
   std::function<void(const std::string&)> onDone_;
   std::function<void()> onCancel_;
   QProcess licenseManagerProcess_;
   QTimer stalledTimer_;
   std::unique_ptr<QMessageBox> pWaitingMsgBox_;
   std::string response_;
   bool commandFinished_ = false;
   bool abort_ = false;
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_LICENSE_COMMAND_PRO_HPP
