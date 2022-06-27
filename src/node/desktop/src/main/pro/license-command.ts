/*
 * license-command.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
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

import { BrowserWindow } from 'electron';
import { LicError } from '../../core/activation/license-error';
import { Err } from '../../core/err';

/**
 * Runs license-manager, waits for completion, and invokes a callback with the response.
 * Shows a modal dialog with option to cancel (after a specified delay) so user knows something
 * is happening and can stop a stalled license-manager operation.
 */
export class LicenseCommand {

  private parentWidget: BrowserWindow | null = null;
  private title = '';
  private message = '';
  private onDone: ((msg: string) => void) | null = null;
  private onCancel: (() => void) | null = null;
  //QProcess licenseManagerProcess_;
  //QTimer stalledTimer_;
  //std::unique_ptr<QMessageBox> pWaitingMsgBox_;
  private commandFinished = false;
  private aborting = false;

  // Run command, get raw response text. Invokes onDone when completed, onCancel if the user
  // cancels the operation. Shows a cancelable progress dialog after specified showDialogDelayMs
  // interval has gone by.
  runLicenseCommand(
    parent: BrowserWindow,
    command: string,
    args: string[],
    title: string,
    message: string,
    showDialogDelayMs: number,
    onDone: (doneMessage: string) => void,
    onCancel: () => void): Err {
  
    // TODO - implement
    return new Error('NYI');
  }

  // Run license-manager command, expects JSON response.
  //
  // If license-manager returns valid JSON, it will invoke the onDone callback with the JSON
  // object as well as the extracted LicError code (including OK) and error message, if any.
  // That is, if the license-manager returns a failure code via proper JSON, onDone is called,
  // not onError. Caller should inspect the returned LicError code to determine success/failure.
  //
  // If the response isn't valid JSON (at a minimum, must be JSON and must have a "result" code)
  // will always show a modal error dialog, then fire the onError callback.
  //
  // If the user cancels the operation (via the dialog shown if the license-manager is taking
  // longer than showMsgOnErrorMs to respond), the onCancel callback is invoked.
  runLicenseJSONCommand(
    parent: BrowserWindow,
    command: string,
    args: string[],
    title: string,
    message: string,
    showDialogDelayMs: number,
    onDone: (json: object, code: LicError) => void,
    onError: () => void,
    onCancel: () => void): Err {

    // TODO - implement
    return new Error('NYI');
  }

  // license-manager still running?
  isRunning(): boolean {
    // TODO - implement
    return false;
  }

  // kill license-manager, take down ui if visible, don't fire callbacks; safe to call even if
  // not currently running a command or showing ui
  abort() {
    // TODO - implement
  }

  // parse a string into JSON; returns error if not valid JSON
  // TODO - do we need this?
  //static core::Error parseJsonResponse(const std::string& response, core::json::Object* pJsonObject);

  // Show error message for un-parseable response from license-manager
  static showInvalidResponseMsgBox(
    parent: BrowserWindow,
    response: string,
    title: string,
    operation: string,
    errorMsg: string) {

    // TODO - implement
  }

  // Show a detailed error message box for a non-successful license-manager response
  static showDetailedErrorMsgBox(
    parent: BrowserWindow,
    statusJson: object,
    title: string,
    msg: string) {

    // TODO - implement
  }

  //void onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus);
  //void onStalled();
  //void onWaitingDialogFinished(int result);
  //void checkForStalled();
}