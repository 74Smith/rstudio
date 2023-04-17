/*
 * utils-pro.test.ts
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

import { describe } from 'mocha';
import { assert } from 'chai';

import { Application } from '../../../../src/main/application';
import { clearApplicationSingleton, setApplication } from '../../../../src/main/app-state';
import { findLicenseManagerPath } from '../../../../src/main/pro/utils-pro';
import { FilePath } from '../../../../src/core/file-path';

describe('Pro Utils', () => {
  beforeEach(() => {
    setApplication(new Application());
  });

  afterEach(() => {
    clearApplicationSingleton();
  });

  it('findLicenseManagerPath gets devMode path', async () => {
    const installPath = new FilePath('my/devMode/path');
    const licManagerPath = findLicenseManagerPath(installPath, true);
    const expectedFilePath = installPath.completePath(
      `activation/license-manager${process.platform === 'win32' ? '.exe' : ''}`,
    );
    assert.equal(licManagerPath.toString(), expectedFilePath.toString());
  });

  it('findLicenseManagerPath gets packaged path', async () => {
    const installPath = new FilePath('my/packaged/path');
    const licManagerPath = findLicenseManagerPath(installPath, false);
    const expectedFilePath = installPath.completePath(
      `bin/license-manager${process.platform === 'win32' ? '.exe' : ''}`,
    );
    assert.equal(licManagerPath.toString(), expectedFilePath.toString());
  });
});
