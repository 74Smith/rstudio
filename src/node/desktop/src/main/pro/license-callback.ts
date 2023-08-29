/*
 * license-callback.ts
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

import { ipcMain } from 'electron';
import EventEmitter from 'events';
import { logger } from '../../core/logger';
import { appState } from '../app-state';
import i18next from 'i18next';

/**
 * This is the main-process side of the GwtCallbacks; dispatched from renderer processes
 * via the ContextBridge.
 */
export class LicenseCallback extends EventEmitter {
  static SHOW_LICENSE = 'desktop_show_license_dialog';

  constructor() {
    super();

    ipcMain.on(LicenseCallback.SHOW_LICENSE, () => {
      logger().logDebug('SHOW_LICENSE');
      appState().activation().getLicenseEngine().showLicenseDialog();
    });

    ipcMain.handle('desktop_get_license_status_description', async () => {
      return appState().activation().licenseStatusDescription();
    });

    ipcMain.handle('desktop_get_license_state_message', async (_event, includeLicensee?: boolean) => {
      return appState().activation().licenseStateMessage(includeLicensee);
    });

    ipcMain.handle('desktop_get_license_key', async () => {
      return appState().activation().licenseKey();
    });

    ipcMain.handle('desktop_get_licensee', async () => {
      return appState().activation().licensee();
    });

    ipcMain.handle('desktop_get_license_status', async () => {
      return appState().activation().licenseStatus();
    });

    ipcMain.handle('desktop_allow_product_usage', async () => {
      return appState().activation().allowProductUsage();
    });

    ipcMain.handle('desktop_remove_license', async () => {
      return appState().activation().removeLicense();
    });

    ipcMain.handle('desktop_activate_license', async (_event, filePath: string) => {
      return appState().activation().activateLicense(filePath);
    });

    ipcMain.on('desktop_get_language', (event) => {
      event.returnValue = i18next.language;
    });
  }
}
