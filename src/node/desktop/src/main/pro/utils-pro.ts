/*
 * utils-pro.ts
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

import { app } from 'electron';
import { FilePath } from '../../core/file-path';
import { fixupExecutablePath } from '../../core/system';

export function findLicenseManagerPath(installPath: FilePath, devMode: boolean): FilePath {
  let licenseManagerBinary = 'license-manager';
  if (app.isPackaged && process.platform === 'darwin' && process.arch === 'arm64') {
    licenseManagerBinary = 'license-manager-arm64';
  }

  if (devMode) {
    const srcCppPath = installPath.completePath('src/cpp');
    if (srcCppPath.existsSync()) {
      // cmake was generated from root of project instead of from the cpp source folder
      installPath = installPath.completePath('src/cpp');
    }
  }
  return fixupExecutablePath(installPath.completePath(`${devMode ? 'activation/' : 'bin/'}${licenseManagerBinary}`));
}
