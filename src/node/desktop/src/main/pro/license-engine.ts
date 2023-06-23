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

import { app, BrowserWindow } from 'electron';
import { FilePath } from '../../core/file-path';

import EventEmitter from 'events';
import i18next from 'i18next';
import { LicError } from '../../core/activation/license-error';
import { LicenseManager, LicenseMode } from '../../core/activation/license-manager';
import {
  getLicenseStateAsMessage,
  LicenseState,
  licenseStateFromJsonString,
  LicenseStatus,
  licenseStatusIsActive,
} from '../../core/activation/license-state';
import { isWithinGracePeriod } from '../../core/activation/license-utils';
import { logger } from '../../core/logger';
import { FunctionInterval, secondsToMs, sleepPromise } from '../../core/wait-utils';
import { computeSignature } from '../../native/license.node';
import { LicenseManagementWindow } from '../../ui/widgets/license-management';
import { appState } from '../app-state';
import { LicenseCommand } from './license-command';
import { findLicenseManagerPath } from './utils-pro';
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
  private licenseState?: LicenseState;
  private licenseManagement?: LicenseManagementWindow;
  private mainWindow?: BrowserWindow;
  private licenseTimer = new FunctionInterval(
    this.onUpdateLicenseState.bind(this),
    secondsToMs(getLicenseCheckIntervalSeconds()),
  );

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
    this.licenseInvoker
      .runLicenseJSONCommand('get-verify')
      .then(({ json, code }) => {
        const licenseState = licenseStateFromJsonString(JSON.stringify(json));
        switch (code) {
          case LicError.OK:
            if (!licenseState.initialized) {
              this.initializeLicenseSystem();
            }
            this.checkForLicenseKey();
            break;
          default:
            this.emitLaunchError();
        }
      })
      .catch((err) => {
        logger().logError('detectLicense() failure');
      });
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
        if (includeLicensee && licenseState.licensee?.trim().length > 0) {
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

  getLicenseKey(): string {
    return this.licenseState?.licenseKey ?? '';
  }

  getLicensee(): string {
    return this.licenseState?.licensee ?? '';
  }

  getLicenseFile(): string {
    return this.licenseState?.licenseFile ?? '';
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
            this.licenseState = licenseStateFromJsonString(JSON.stringify(json));
            if (this.licenseState.status === LicenseStatus.LicenseExpired) {
              // The license may be valid and successfully activated; however, it could have expired already.
              // Instead of returning success, return the relevant expiration message.
              errorMessage = getLicenseStateAsMessage(this.licenseState);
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

    return errorMessage;
  }

  /**
   * Remove license file by deleting the .lic file.
   * @returns a message to communicate the result of the license removal.
   */
  removeLicenseFile(): string {
    let errorMessage = '';
    const licenseLocation = this.getLicenseFile();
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

  getMainWindow(): BrowserWindow | undefined {
    return this.mainWindow;
  }

  showLicenseDialog() {
    if (this.licenseManagement) {
      return;
    }

    this.licenseManagement = new LicenseManagementWindow(this.mainWindow);
    this.licenseManagement
      .showModal()
      .then((data) => {
        this.licenseManagement = undefined;
        const [dialogData] = data;
        if (dialogData?.shouldQuit) {
          app.quit();
        } else {
          this.detectLicense();
        }
      })
      .catch((err) => {
        logger().logError(err);
      });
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
    const args = ['--userspace'];
    this.licenseInvoker
      .runLicenseJSONCommand('initialize', args)
      .then(({ json, code }) => {
        switch (code) {
          case LicError.OK:
          case LicError.TRIAL_EXPIRED:
          case LicError.VM:
            if (code === LicError.VM) {
              // show VM needs Internet message
            }
            this.checkForLicenseKey();
            break;
          default:
            this.emitLaunchError(`Error initializing license system: ${JSON.stringify(json)}`);
        }
      })
      .catch((err) => {
        logger().logError(err);
      });
  }

  private determineTrialType() {
    this.licenseManager.mode = this.trialType === 'FILE' ? LicenseMode.LICENSE_LOCAL_FILE : LicenseMode.LICENSE_TRIAL;
    this.checkLicenseStatus();
  }

  // look for a license key
  private checkForLicenseKey() {
    this.licenseInvoker
      .runLicenseJSONCommand('status-offline')
      .then(({ json, code }) => {
        this.licenseState = licenseStateFromJsonString(JSON.stringify(json));
        switch (code) {
          case LicError.OK:
            if (this.licenseState.hasTrial && this.licenseState.trialType) {
              const trialType = this.licenseState.trialType.toLowerCase();
              if (trialType === 'unverified') {
                this.trialType = 'UNVERIFIED';
              } else if (trialType === 'verified') {
                this.trialType = 'VERIFIED';
              } else if (trialType === 'file') {
                this.trialType = 'FILE';
              }
            }
            if (this.licenseState.licenseKey) {
              // determine trial type, if any
              this.determineTrialType();
            } else {
              this.licenseManager.mode = this.licenseState.licenseFile
                ? LicenseMode.LICENSE_LOCAL_FILE
                : LicenseMode.LICENSE_LOCAL;
              this.checkLicenseStatus();
            }
            break;
          default:
            this.emitLaunchError();
        }
      })
      .catch((err) => {
        logger().logError(err);
      });
  }

  // finally, see if we have a valid license based on detected configuration
  private checkLicenseStatus() {
    switch (this.licenseManager.mode) {
      case LicenseMode.LICENSE_TRIAL:
      case LicenseMode.LICENSE_LOCAL:
      case LicenseMode.LICENSE_LOCAL_FILE:
        // reset with new local license
        break;
      case LicenseMode.LICENSE_UNKNOWN:
      default:
        this.emitLaunchError('Unsupported license type');
        break;
    }

    if (this.licenseManager.mode === LicenseMode.LICENSE_LOCAL) {
      // set license expired
      // show message that license is expired
    } else {
      // update license state
      // check allow product usage
      // if not allowed, show license dialog
      // if allowed, start license timer and start first session
    }
    this.allowProductUsage()
      .then(async (allowProductUsage) => {
        if (allowProductUsage) {
          this.licenseTimer.start();
          if (!this.mainWindow) {
            appState().activation().emitLaunchFirstSession();
          } else {
            // inform main window that the license state may have changed (e.g. we potentially
            // went from a state where a warning bar was shown, to not needing the warning bar, or
            // in rare cases, the message changed)
            this.updateLicenseWarningBar().catch((err) => {
              logger().logError(err);
            });
          }
        } else {
          this.showLicenseDialog();
        }
      })
      .catch((err) => {
        logger().logError(`detectLicense() - ${err}`);
        this.emitLaunchError(err);
      });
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
        this.licenseState = licenseStateFromJsonString(licenseJsonString);
        return this.licenseState;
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
