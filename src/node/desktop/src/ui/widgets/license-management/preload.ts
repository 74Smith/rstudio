import { contextBridge, ipcRenderer } from 'electron';
import { getDesktopBridge } from '../../../renderer/desktop-bridge';
import { getDesktopLoggerBridge, logString } from '../../../renderer/logger-bridge';

export interface LicenseCallbackData {
  path?: string;
}

export interface LicenseCallbacks {
  // showDevTools(): void;
}

const callbacks: LicenseCallbacks = {
  // showDevTools: () => {
  //   ipcRenderer.send('show-dev-tools');
  //   logString('debug', 'Showing Chrome dev tools');
  // }
};

contextBridge.exposeInMainWorld('desktopLogger', getDesktopLoggerBridge());
contextBridge.exposeInMainWorld('desktopBridge', getDesktopBridge());

// can use for license ui specific callbacks
// contextBridge.exposeInMainWorld('callbacks', callbacks);
