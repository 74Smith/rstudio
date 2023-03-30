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
import { Err } from '../../core/err';
import { LicenseCommand } from './license-command';
import { appState } from '../app-state';
import { findLicenseManagerPath } from './utils-pro';
import EventEmitter from 'events';
import { DesktopActivation } from '../activation-overlay';
import { logger } from '../../core/logger';
import { LicenseState, LicenseStatus, stringToLicenseState } from '../../core/activation/license-state';
import { daysLeftStr, isNearToExpiration, isWithinGracePeriod } from '../../core/activation/license-utils';
import { initI18n } from '../i18n-manager';
import i18next from 'i18next';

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

  constructor() {
    super();
    initI18n();
  }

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

  async currentLicenseStateMessage(includeNonAlert = false): Promise<string> {
    return this.licenseInvoker
      .runLicenseCommand('verify')
      .then((verifyOutput: string) => {
        const endOfSignature = verifyOutput.indexOf('\n');
        // TODO: verify outputSignature -- see validateSignedMessage in src/cpp/core/activation/Activation.cpp
        // const outputSignature = verifyOutput.substring(0, endOfSignature + 1);
        const licenseJsonString = verifyOutput.substring(endOfSignature + 1);
        const licenseState = stringToLicenseState(licenseJsonString);
        return this.constructLicenseStateMessage(licenseState, includeNonAlert);
      })
      .catch((err) => {
        logger().logError(err);
        return '';
      });
  }

  constructLicenseStateMessage(state: LicenseState, includeNonAlert = false): string {
    if (state.status === LicenseStatus.LicenseEvaluation) {
      if (isNearToExpiration(state.daysLeft) || includeNonAlert) {
        return i18next.t('licenseDialog.licenseEvaluationEndsInText', { expirationTime: daysLeftStr(state.daysLeft) });
      }
    } else if (state.status === LicenseStatus.LicenseActivated) {
      if (isNearToExpiration(state.daysLeft) || includeNonAlert) {
        return i18next.t('licenseDialog.licenseWillExpireInText', { expirationTime: daysLeftStr(state.daysLeft) });
      }
    } else if (state.status === LicenseStatus.LicenseExpired) {
      if (isWithinGracePeriod(state.daysLeft, state.expiration)) {
        return i18next.t('licenseDialog.licenseExpiredGracePeriodText');
      } else {
        return i18next.t('licenseDialog.licenseExpiredText');
      }
    } else {
      logger().logError('License status unknown. Could not construct license state message.');
    }
    return '';
  }

  async licenseStatus(): Promise<string> {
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
    // TODO - implement
    return '';
  }

  getLicensee(): string {
    // TODO - implement
    return '';
  }

  getLicenseFile(): string {
    // TODO - implement
    return '';
  }

  getTrialType(): TrialType {
    // TODO - implement
    return 'NONE';
  }

  releaseLicense() {
    // TODO - implement
  }

  /**
   * Install a license file
   */
  installLicenseFile(
    parentWidget: BrowserWindow,
    licenseFilePath: FilePath,
    onInstalled: () => void,
    onError: () => void,
    onCancel: () => void,
  ): Err {
    // TODO - implement
    return null;
  }

  /**
   * Remove license file
   */
  removeLicenseFile(
    parentWidget: BrowserWindow,
    onRemoved: () => void,
    onError: () => void,
    onCancel: () => void,
  ): Err {
    // TODO - implement
    return null;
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

  // show a messagebox (if message length > 0) then exit the program
  private emitLaunchError(message = '') {
    appState().activation().emitLaunchError(message);
  }
}
