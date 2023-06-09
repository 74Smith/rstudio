/*
 * license-command.ts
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

import { execFile } from 'child_process';
import util from 'util';

import { LicError } from '../../core/activation/license-error';
import { logger } from '../../core/logger';
import { appState } from '../app-state';

export class LicenseCommand {
  /**
   * Run license-manager command and return raw response text. Throws exceptions for errors
   * related to starting license-manager.
   */
  async runLicenseCommand(command: string, args: string[] = []): Promise<string> {
    const execFilePromise = util.promisify(execFile);

    const argList = [command, ...args];
    const licenseManagerPath = appState().activation().getLicenseEngine().licenseManagerPath();
    const workingDir = licenseManagerPath.getParent().getAbsolutePath();

    const { stdout, stderr } = await execFilePromise(licenseManagerPath.getAbsolutePath(), argList, {
      cwd: workingDir,
    });

    if (stderr.length > 0) {
      logger().logWarning(`stderr from license-manager: ${stderr}`);
    }
    return stdout;
  }

  /**
   * Run license-manager command, expects JSON response.
   *
   * If license-manager returns valid JSON, this function fulfills the promise with the JSON
   * object as well as the extracted LicError code (including OK) and error message, if any.
   *
   * If the license-manager returns a failure code via proper JSON, the promise is
   * fulfilled and caller must inspect the returned LicError code to determine success/failure.
   *
   * If the response isn't valid JSON (at a minimum, must be JSON and must have a "result" code)
   * an error is thrown. Errors are also thrown if license-manager cannot be executed.
   */
  // eslint-disable-next-line max-len
  async runLicenseJSONCommand(command: string, args: string[] = []): Promise<{ json: object; code: LicError }> {
    interface JSONWithResult {
      result: number;
    }
    
    const rawResult = await this.runLicenseCommand(command, args.concat('--output=json'));
    const json: JSONWithResult = JSON.parse(rawResult);
    return { json: json, code: json.result };
  }
}
