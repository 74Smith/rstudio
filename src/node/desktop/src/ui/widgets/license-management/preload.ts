import { contextBridge, ipcRenderer } from 'electron';
import { getDesktopLoggerBridge, logString } from '../../../renderer/logger-bridge';

export interface LicenseCallbackData {
  path?: string;
}

export interface LicenseCallbacks {
  getLicenseStatus(): Promise<string>;
}

const callbacks: LicenseCallbacks = {
  getLicenseStatus: async () => {
    const response = await ipcRenderer.invoke('get-license-status');
    logString('debug', response);
    return response;
  }
};

contextBridge.exposeInMainWorld('desktopLogger', getDesktopLoggerBridge());
contextBridge.exposeInMainWorld('callbacks', callbacks);
