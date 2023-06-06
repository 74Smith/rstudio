/*
 * activation-overlay.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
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
import { EventEmitter } from 'events';
import { FilePath } from '../core/file-path';
import { LicenseEngine } from './pro/license-engine';
import { LicenseCallback } from './pro/license-callback';

export class DesktopActivation extends EventEmitter {
  static LAUNCH_FIRST_SESSION = 'desktop-activation-launch_first_session';
  static LAUNCH_ERROR = 'desktop-activation-launch_error';

  // pro-only start
  static DETECT_LICENSE = 'desktop-activation-detect_license';
  private licenseEngine: LicenseEngine = new LicenseEngine();
  licenseCallback?: LicenseCallback;

  constructor() {
    super();
    this.licenseCallback = new LicenseCallback();
  }
  // pro-only end

  getInitialLicense(installPath: FilePath, devMode: boolean): void {
    this.licenseEngine.on(DesktopActivation.DETECT_LICENSE, this.licenseEngine.detectLicense.bind(this.licenseEngine));

    if (this.licenseEngine.locateLicenseManager(installPath, devMode)) {
      this.licenseEngine.emit(DesktopActivation.DETECT_LICENSE);
    }
  }

  /**
   * Set main window, so we can supply it as default parent of message boxes
   */
  setMainWindow(window: BrowserWindow): void {
    this.licenseEngine.setMainWindow(window);
  }

  /**
   * @returns Name of product edition, for use in UI
   */
  editionName(): string {
    return 'RStudio Pro';
  }

  /**
   * start a session after validating initial license
   */
  emitLaunchFirstSession(): void {
    this.emit(DesktopActivation.LAUNCH_FIRST_SESSION);
  }

  /**
   * show a messagebox (if message is non-empty) then exit the program
   */
  // eslint-disable-next-line @typescript-eslint/no-unused-vars
  emitLaunchError(message: string): void {
    this.emit(DesktopActivation.LAUNCH_ERROR, message);
  }

  // pro-only below

  /**
   * detect (or re-detect) license status
   */
  emitDetectLicense(): void {}

  /**
   * no longer need to show a license warning bar
   */
  // eslint-disable-next-line @typescript-eslint/no-unused-vars
  emitUpdateLicenseWarningBarSignal(message: string): void {}

  getLicenseEngine(): LicenseEngine {
    return this.licenseEngine;
  }

  /**
   * Verifies the license state and determines if product usage
   * is allowed.
   * @returns true if product usage is allowed, false otherwise.
   */
  async allowProductUsage(): Promise<boolean> {
    return this.licenseEngine.allowProductUsage();
  }

  /**
   * @returns License state description if expired or within certain time window before
   * expiring, otherwise empty string.
   */
  async licenseStateMessage(includeLicensee?: boolean): Promise<string> {
    return this.licenseEngine.licenseStateMessage(true, includeLicensee);
  }

  licenseKey(): string {
    return this.licenseEngine.getLicenseKey();
  }

  licensee(): string {
    return this.licenseEngine.getLicensee();
  }

  async licenseStatus(): Promise<string> {
    return this.licenseEngine.getLicenseStatus();
  }

  /**
   * @returns Description of license state
   */
  async licenseStatusDescription(): Promise<string> {
    return this.licenseEngine.licenseStatusDescription();
  }

  async removeLicense(): Promise<string> {
    return this.licenseEngine.removeLicenseFile();
  }

  async activateLicense(filePath: string): Promise<string> {
    return this.licenseEngine.installLicenseFile(filePath);
  }
}
