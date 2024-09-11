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
import { computeSignature } from '../../../../src/native/license.node';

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

  it('license verify', () => {
    // eslint-disable-next-line max-len
    const sig1 = computeSignature('{"status":"expired","product-key":"I68H-E8VF-KFBA-IC5M-3E9I-N9PK-G6TA","has-key":true,"has-trial":false,"license-file":"/Users/tmok/.rstudio-desktop/XcNDXqPXoJYDLCrfXeWLNE1yDfgB9kPQvEuP64mz-1652723176719.lic","licensee":"RStudio (Test Account)","expiration":1681516800000.0,"days-left":0,"license-engine":"1.0.0.0","license-scope":"system","result":0,"ts":1681940176091.0}');
    
    assert.equal(sig1.toString('base64'), 'G1p57EuQ+oFGwYzpxv3KdJGdYCvmaqm0HnIy88cFC7E=');
    
    // eslint-disable-next-line max-len
    const sig2 = computeSignature('{"status":"expired","product-key":"I68H-E8VF-KFBA-IC5M-3E9I-N9PK-G6TA","has-key":true,"has-trial":false,"license-file":"/Users/tmok/.rstudio-desktop/XcNDXqPXoJYDLCrfXeWLNE1yDfgB9kPQvEuP64mz-1652723176719.lic","licensee":"RStudio (Test Account)","expiration":1681516800000.0,"days-left":0,"license-engine":"1.0.0.0","license-scope":"system","result":0,"ts":1682700867569.0}');
    assert.equal(sig2.toString('base64'), 'y3SAWgvOB+Qre9fyVcI33uyco4fv7E0Jv/NLCPszbVI=');
  });
});
