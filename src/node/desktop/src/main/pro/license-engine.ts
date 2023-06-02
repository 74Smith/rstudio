/*
 * license-engine.ts
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import { BrowserWindow } from 'electron';
import { FilePath } from '../../core/file-path';

import { LicError } from '../../core/activation/license-error';
import { LicenseManager, LicenseMode } from '../../core/activation/license-manager';
import { LicenseCommand } from './license-command';
import { appState } from '../app-state';
import { findLicenseManagerPath } from './utils-pro';
import EventEmitter from 'events';
import { DesktopActivation } from '../activation-overlay';
import { logger } from '../../core/logger';
import {
  getLicenseStateAsMessage,
  LicenseState,
  licenseStateFromJsonString,
  LicenseStatus,
  licenseStatusIsActive,
} from '../../core/activation/license-state';
import i18next from 'i18next';
import { isWithinGracePeriod } from '../../core/activation/license-utils';
import { FunctionInterval, secondsToMs, sleepPromise } from '../../core/wait-utils';
import { computeSignature } from '../../native/license.node';
import { executeJavaScript, getNumericEnvVar } from '../utils';

export type TrialType = 'NONE' | 'VERIFIED' | 'UNVERIFIED' | 'FILE';

// See src/cpp/desktop/pro/DesktopLocalLicensePro.cpp - localRefreshIntervalMS
const LICENSE_INTERVAL_SECONDS = 30;
const LICENSE_RETRY_SECONDS = 50;

/**
 * LicenseEngine: responsible for detecting and monitoring license status by launching
 * license-manager and parsing the results.
 */
export class LicenseEngine extends EventEmitter {
  private licenseManager = new LicenseManager();
  private licenseInvoker = new LicenseCommand();
  private licenseTimer = new FunctionInterval(
    this.onUpdateLicenseState.bind(this),
    secondsToMs(getLicenseCheckIntervalSeconds()),
  );
  mainWindow: BrowserWindow | null = null;

  // if true, there is no trial (expired or otherwise)
  hasNoTrial = false;

  trialType: TrialType = 'NONE';

  //std::unique_ptr<License> pLicense_;

  /**
   * Kick off license-system initialization and detection; when this completes it will
   * do one of the following:
   *
   * - show the Manage License dialog (i.e. no license or trial was detected)
   * - show an error message dialog then quit (something seriously broken)
   * - launch the first session (if there isn't already a main window)
   * - resume normal operation of the application (i.e. a license was detected and we
   *   already have a main window)
   * - can be invoked via emit(DesktopActivation.DETECT_LICENSE)
   */
  detectLicense() {
    // TODO - implement

    // part of src/cpp/desktop/pro/DesktopLocalLicensePro.cpp LocalLicense::acquireLicense()
    this.licenseTimer.start();
    if (!this.mainWindow) {
      appState().activation().emit(DesktopActivation.LAUNCH_FIRST_SESSION);
    } else {
      this.updateLicenseWarningBar();
    }
  }

  /**
   *
   * @param installPath
   * @param devMode
   * @returns
   */
  locateLicenseManager(installPath: FilePath, devMode: boolean): boolean {
    // populate licenseManager values
    this.licenseManager.mode = LicenseMode.LICENSE_UNKNOWN;
    this.licenseManager.licenseManagerPath = findLicenseManagerPath(installPath, devMode);
    if (!this.licenseManager.licenseManagerPath.existsSync()) {
      this.emitLaunchError('Required product component not found.');
      return false;
    }
    return true;
  }

  async allowProductUsage(): Promise<boolean> {
    return this.getLicenseState()
      .then((licenseState) => {
        return (
          licenseStatusIsActive(licenseState.status) ||
          (licenseState.status === LicenseStatus.LicenseExpired &&
            isWithinGracePeriod(licenseState.daysLeft, licenseState.expiration))
        );
      })
      .catch((err) => {
        logger().logError(err);
        return false;
      });
  }

  async licenseStateMessage(includeNonAlert = true, includeLicensee = false): Promise<string> {
    return this.getLicenseState()
      .then((licenseState: LicenseState) => {
        let msg = '';
        if (includeLicensee) {
          msg = `${i18next.t('licenseDialog.licenseeLabel')}: ${licenseState.licensee}\n`;
        }
        return msg.concat(getLicenseStateAsMessage(licenseState, includeNonAlert));
      })
      .catch((err) => {
        logger().logError(err);
        return '';
      });
  }

  async licenseStatusDescription(): Promise<string> {
    return this.licenseInvoker
      .runLicenseCommand('status')
      .then((licenseStatus: string) => {
        return licenseStatus;
      })
      .catch((err) => {
        logger().logError(err);
        return '';
      });
  }

  licenseManagerPath(): FilePath {
    return this.licenseManager.licenseManagerPath;
  }

  /**
   * License engine tracks if we have a main window; used to know if we're performing a
   * licensing operation in the context of starting up, or in the context where we've already
   * got a window/session.
   */
  setMainWindow(mainWindow: BrowserWindow) {
    this.mainWindow = mainWindow;
  }

  getLicenseMode(): LicenseMode {
    // TODO - implement
    return LicenseMode.LICENSE_UNKNOWN;
  }

  async getLicenseKey(): Promise<string> {
    return (await this.getLicenseState()).licenseKey;
  }

  async getLicensee(): Promise<string> {
    return (await this.getLicenseState()).licensee;
  }

  async getLicenseFile(): Promise<string> {
    return (await this.getLicenseState()).licenseFile;
  }

  async getLicenseStatus(): Promise<string> {
    return (await this.getLicenseState()).status as string;
  }

  getTrialType(): TrialType {
    // TODO - implement
    return 'NONE';
  }

  /**
   * Install a license file
   */
  async installLicenseFile(filePath: string): Promise<string> {
    let errorMessage = '';
    await this.licenseInvoker
      .runLicenseJSONCommand('activate-file', [filePath])
      .then(({ json, code }) => {
        switch (code) {
          case LicError.OK: {
            const licenseState = licenseStateFromJsonString(JSON.stringify(json));
            if (licenseState.status === LicenseStatus.LicenseExpired) {
              // The license may be valid and successfully activated; however, it could have expired already.
              // Instead of returning success, return the relevant expiration message.
              errorMessage = getLicenseStateAsMessage(licenseState);
              logger().logWarning(errorMessage);
            }
            break;
          }
          default: {
            errorMessage = i18next.t('licenseDialog.activateLicenseErrorCodeMessage', { code: code });
            logger().logError(errorMessage);
            break;
          }
        }
      })
      .catch((err) => {
        errorMessage = i18next.t('licenseDialog.activateLicenseErrorMessage');
        logger().logWarning(errorMessage);
        logger().logError(err);
      });

    this.detectLicense();
    return errorMessage;
  }

  /**
   * Remove license file by deleting the .lic file.
   * @returns a message to communicate the result of the license removal.
   */
  async removeLicenseFile(): Promise<string> {
    let errorMessage = '';
    const licenseLocation = await this.getLicenseFile();
    const licenseFile = new FilePath(licenseLocation);

    if (!licenseFile.existsSync()) {
      errorMessage = i18next.t('licenseDialog.licenseFileNotFound');
      logger().logError(errorMessage);
    } else {
      const error = licenseFile.removeSync();
      if (error) {
        errorMessage = i18next.t('licenseDialog.unableToDeleteLicenseFile');
        logger().logError(errorMessage);
      }
    }

    this.detectLicense();
    return errorMessage;
  }

  getMainWindow(): BrowserWindow | null {
    return this.mainWindow;
  }

  showLicenseDialog(showQuitButton: boolean) {
    // TODO - implement
  }

  getLicenseManager(): LicenseManager {
    return this.licenseManager;
  }

  /**
   * This function is called periodically to verify if the user should be allowed to
   * continue their usage of RStudio. If the user's license has expired, or if they
   * have an invalid license, we will:
   *   1) silently retry license detection automatically in case something went wrong
   *   2) ask the user if they'd like to retry
   * If after the retries, we still can't detect an active, valid license, then we will
   * prompt the user to restart RStudio and quit the application once they acknowledge
   * the message.
   *
   * See QT equivalent: src/cpp/desktop/pro/DesktopLocalLicensePro.cpp
   */
  private async onUpdateLicenseState() {
    if (await this.allowProductUsage()) {
      return;
    }

    this.licenseTimer.stop();

    // Try to silently deal with cases where: (1) computer was suspended in the middle of
    // previous updateLicenseState(), allowing the license result metadata to expire before
    // checking it or (2) having several sessions running when system was suspended caused
    // unexplained licensing errors upon resume that cleared up when retried after a delay.
    // See https://github.com/rstudio/rstudio-pro/issues/677.
    const retryDelay = getLicenseRetryDelaySeconds();
    for (let retryAttempt = 1; retryAttempt <= 5; retryAttempt++) {
      if (await this.allowProductUsage()) {
        this.licenseTimer.start();
        return;
      }
      await sleepPromise(retryAttempt * retryDelay);
    }

    // If we reach this point, the license was lost while using the product. This should be a rare
    // occurrence.
    if (!this.mainWindow) {
      logger().logError(new Error('Error occurred in main window while showing license manage prompt dialog'));
      this.licenseTimer.start();
      return null;
    }

    // Give the user an opportunity to select a valid license, or to quit RStudio. Upon restart,
    // will have the option to manage the license.
    const licenseStateMessage = await this.licenseStateMessage();
    await executeJavaScript(
      this.mainWindow.webContents,
      `window.desktopHooks.promptToManageLicense('${licenseStateMessage}')`,
    ).catch((error) => {
      logger().logError(new Error('Error occurred while showing license manage prompt dialog: ' + error));
      this.licenseTimer.start();
    });
  }

  private async updateLicenseWarningBar() {
    const mainWindow = this.getMainWindow();
    if (!mainWindow) {
      logger().logError(new Error('Error occurred while displaying license expiry warning bar'));
      return;
    }
    const licenseStateMessage = await this.licenseStateMessage(false);
    await executeJavaScript(
      mainWindow.webContents,
      `window.desktopHooks.updateLicenseWarningBar("${licenseStateMessage}")`,
    );
  }

  // steps performed to initialize license system and check for a license

  // license-manager initialize (if needed)
  private initializeLicenseSystem() {
    // TODO - implement
  }

  // look for a license key
  private checkForLicenseKey() {
    // TODO - implement
  }

  // determine trial type, if any
  private determineTrialType() {
    // TODO - implement
  }

  // finally, see if we have a valid license based on detected configuration
  private checkLicenseStatus() {
    // TODO - implement
  }

  private async getLicenseState(): Promise<LicenseState> {
    return this.licenseInvoker
      .runLicenseCommand('verify')
      .then((verifyOutput: string) => {
        const endOfSignature = verifyOutput.indexOf('\n');
        const licenseJsonString = verifyOutput.substring(endOfSignature + 1).trim();
        const outputSignature = verifyOutput.substring(0, endOfSignature + 1).trim();

        const licenseSignature = computeSignature(licenseJsonString);

        if (outputSignature !== licenseSignature) {
          throw new Error('license status could not be verified');
        }
        return licenseStateFromJsonString(licenseJsonString);
      })
      .catch((err) => {
        const errorMsg = `Could not retrieve license state: ${err}`;
        logger().logError(errorMsg);
        throw Error(errorMsg);
      });
  }

  // show a messagebox (if message length > 0) then exit the program
  private emitLaunchError(message = '') {
    appState().activation().emitLaunchError(message);
  }
}

/**
 * Uses the lower value between the default interval seconds and the
 * environment variable, to prevent users from extending the license
 * update check interval beyond the default.
 * @returns The number of seconds between each license update check.
 */
function getLicenseCheckIntervalSeconds(): number {
  // Suggested value for testing: RSTUDIO_DESKTOP_LICENSE_INTERVAL_SECONDS=3
  const envVar = getNumericEnvVar('RSTUDIO_DESKTOP_LICENSE_INTERVAL_SECONDS');
  if (envVar && envVar > 0) {
    return Math.min(envVar, LICENSE_INTERVAL_SECONDS);
  }
  return LICENSE_INTERVAL_SECONDS;
}

/**
 * Uses the lower value between the default retry seconds and the
 * environment variable, to prevent users from extending the license
 * retry delay beyond the default.
 * @returns The number of seconds to delay each license check retry.
 */
function getLicenseRetryDelaySeconds(): number {
  // Suggested value for testing: RSTUDIO_DESKTOP_LICENSE_RETRY_SECONDS=0.1
  const envVar = getNumericEnvVar('RSTUDIO_DESKTOP_LICENSE_RETRY_SECONDS');
  if (envVar && envVar > 0) {
    return Math.min(envVar, LICENSE_RETRY_SECONDS);
  }
  return LICENSE_RETRY_SECONDS;
}
