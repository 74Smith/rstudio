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
#include <core/activation/LicenseError.hpp>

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
 * Shows a modal dialog with option to cancel (after a specified delay) so user knows something
 * is happening and can stop a stalled license-manager operation.
 */
class LicenseCommand : public QObject
{
   Q_OBJECT
public:
   LicenseCommand();
   ~LicenseCommand() override;

   // Run command, get raw response text. Invokes onDone when completed, onCancel if the user
   // cancels the operation. Shows a cancelable progress dialog after specified showDialogDelayMs
   // interval has gone by.
   core::Error runLicenseCommand(
         QWidget* pParent,
         const QString& command,
         const QStringList& args,
         const QString& title,
         const QString& message,
         int showDialogDelayMs,
         std::function<void(const std::string&)> onDone,
         std::function<void()> onCancel);

   // Same as above but with a default 2 second delay before showing the dialog
   core::Error runLicenseCommand(
         QWidget* pParent,
         const QString& command,
         const QStringList& args,
         const QString& title,
         const QString& message,
         std::function<void(const std::string&)> onDone,
         std::function<void()> onCancel);

   // Run license-manager command, expects JSON response.
   //
   // If license-manager returns valid JSON, it will invoke the onDone callback with the JSON
   // object as well as the extracted LicError code (including OK) and error message, if any.
   // That is, if the license-manager returns a failure code via proper JSON, onDone is called,
   // not onError. Caller should inspect the returned LicError code to determine success/failure.
   //
   // If "showMsgOnError" is true, then will show an error message dialog if the JSON's result
   // code is not LicError::OK, using the error text from the JSON response, if any. It will still
   // invoke onDone after showing that error.
   //
   // If the response isn't valid JSON (at a minimum, must be JSON and must have a "result" code)
   // will always show a modal error dialog, then fire the onError callback.
   //
   // If the user cancels the operation (via the dialog shown if the license-manager is taking
   // longer than showMsgOnErrorMs to respond), the onCancel callback is invoked.
   core::Error runLicenseCommand(
         QWidget* pParent,
         const QString& command,
         const QStringList& args,
         const QString& title,
         const QString& message,
         bool showMsgOnError,
         int showDialogDelayMs,
         std::function<void(const core::json::Object& json,
                            core::activation::LicError code,
                            const QString& errorMsg)> onDone,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Same as above, but with a default 2-second delay for showing dialog
   core::Error runLicenseCommand(
         QWidget* pParent,
         const QString& command,
         const QStringList& args,
         const QString& title,
         const QString& message,
         bool showMsgOnError,
         std::function<void(const core::json::Object& json,
                            core::activation::LicError code,
                            const QString& errorMsg)> onDone,
         std::function<void()> onError,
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

   // Show error message for un-parsable response from license-manager
   static void showInvalidResponseMsgBox(
         QWidget* pParent,
         const std::string& response,
         const QString& title,
         const QString& operation,
         const QString& errorMsg);

   // Show error message box with information text
   static void showErrorResponseMsgBox(
      QWidget* pParent,
      const QString& title,
      const QString& operation,
      const QString& errorMsg);

   // Build formatted error message from a response
   static QString extractDetailedError(const core::json::Object& statusJson);

   // Show a detailed error message box for a non-successful license-manager response
   static void showDetailedErrorMsgBox(
      QWidget*pParent,
      const core::json::Object& statusJson,
      const QString& title,
      const QString& msg);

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
