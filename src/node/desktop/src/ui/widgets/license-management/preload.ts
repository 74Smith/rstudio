/*
 * preload.ts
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

import { app, contextBridge, ipcRenderer, webUtils } from 'electron';
import { getDesktopBridge } from '../../../renderer/desktop-bridge';
import { getDesktopLoggerBridge } from '../../../renderer/logger-bridge';
import { LicenseState } from '../../../core/activation/license-state';

// TODO: move license data (status, expiry, etc.) to this interface
export interface LicenseCallbackData {
  licenseState?: LicenseState;
  shouldQuit: boolean;
}

export interface LicenseDialogCallbacks {
  closeDialog(data: LicenseCallbackData): Promise<boolean>;
  getLanguage(): string;
}

const callbacks: LicenseDialogCallbacks = {
  closeDialog: async (data: LicenseCallbackData) => {
    const result = await ipcRenderer.invoke('desktop_license_dialog_close', data);
    return result;
  },
  getLanguage: () : string => {
    const language = ipcRenderer.sendSync('desktop_get_language');
    return language;
  }
};

contextBridge.exposeInMainWorld('desktopLogger', getDesktopLoggerBridge());
contextBridge.exposeInMainWorld('desktopBridge', getDesktopBridge());
contextBridge.exposeInMainWorld('appIsPackaged', () => {
  return app.isPackaged;
});
contextBridge.exposeInMainWorld('licenseDialogCallbacks', callbacks);
contextBridge.exposeInMainWorld('api', {
  getFilePath: (file: File) => {
    return webUtils.getPathForFile(file);
  }
});
