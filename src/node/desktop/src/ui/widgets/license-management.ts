/*
 * license-management.ts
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
import { logger } from '../../core/logger';
import { appState } from '../../main/app-state';
import { ModalDialog } from '../modal-dialog';
import { LicenseCallbackData } from './license-management/preload';

declare const LICENSE_MANAGEMENT_WEBPACK_ENTRY: string;
declare const LICENSE_MANAGEMENT_PRELOAD_WEBPACK_ENTRY: string;

export class LicenseManagementWindow extends ModalDialog<LicenseCallbackData | null> {

  constructor(parentWindow: BrowserWindow | null = null) {
    super(LICENSE_MANAGEMENT_WEBPACK_ENTRY, LICENSE_MANAGEMENT_PRELOAD_WEBPACK_ENTRY, parentWindow);
  }

  async onShowModal(): Promise<LicenseCallbackData | null> {
    this.webContents.send('initialize', { count: 5 });

    return new Promise((resolve) => {
      this.addIpcHandler('get-license-status', async (_event) => {
        return appState().activation().getLicenseEngine().licenseStatus();
      });

      this.on('closed', () => {
        logger().logDebug('Close license dialog event');
        return resolve(null);
      });
    });
  }

}
