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

import { FilePath } from '../../core/file-path';
import { fixupExecutablePath } from '../../core/system';
import { findComponents } from '../utils';

export function findLicenseManagerPath(installPath: FilePath, devMode: boolean): FilePath {

  let activationPath: FilePath = new FilePath();

  if (devMode) {
    const [currentPath] = findComponents();
    activationPath = currentPath.completePath('activation/license-manager');
  }

  if (activationPath.isEmpty()) {
    // check for running in a bundle
    if (installPath.completePath('Info.plist').existsSync()) {
      activationPath = installPath.completePath('MacOS/license-manager');
    } else {
      activationPath = installPath.completePath('bin/license-manager');
    }
  }
  fixupExecutablePath(activationPath);
  return activationPath;
}

export function preventAppQuitOnLastWindowClosed() {
  // TODO - do we need to implement this for Electron?
  // if (!activation().getLicenseEngine().getMainWindow()) {
  //   qApp->setQuitOnLastWindowClosed(false);
  // }
}
