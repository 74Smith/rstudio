/*
 * license-manager.ts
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

import { FilePath } from '../file-path';

export enum LicenseMode {
  LICENSE_UNKNOWN = 0, // licensing mode not known

  // LICENSE_LOCAL deprecated for RDP in v1.4-juliet-rose
  LICENSE_LOCAL, // activated with license key, may be expired
  LICENSE_LOCAL_FILE, // license-file

  // LICENSE_REMOTE_* are deprecated for RDP in v1.4-juliet-rose
  LICENSE_REMOTE, // manually configured license-server
  LICENSE_REMOTE_ENV, // license-server configured via environment variable
  LICENSE_REMOTE_AUTO, // auto-detected license-server

  LICENSE_TRIAL, // free trial, may be expired
  LICENSE_MAX
}

// Info needed to talk to license-manager
export class LicenseManager {
  mode: LicenseMode = LicenseMode.LICENSE_UNKNOWN;
  licenseManagerPath: FilePath = new FilePath();
  userSpace = false;
}
