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
} from '../../core/activation/license-state';
import i18next from 'i18next';
import { computeSignature } from '../../native/license.node';

export type TrialType = 'NONE' | 'VERIFIED' | 'UNVERIFIED' | 'FILE';

/**
 * LicenseEngine: responsible for detecting and monitoring license status by launching
 * license-manager and parsing the results.
 */
export class LicenseEngine extends EventEmitter {
  private licenseManager = new LicenseManager();
  private licenseInvoker = new LicenseCommand();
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
    appState().activation().emit(DesktopActivation.LAUNCH_FIRST_SESSION);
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

  allowProductUsage(): LicError {
    // TODO - implement
    return LicError.OK;
  }

  async licenseStateMessage(includeNonAlert = true): Promise<string> {
    return this.getLicenseState()
      .then((licenseState: LicenseState) => {
        return getLicenseStateAsMessage(licenseState, includeNonAlert);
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
