/*
 * TestModelLoader.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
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

import { promises as fsp } from 'fs';
import { resolve } from 'path';
import { IModel } from './Interface';

const modelCache = new Map<string, IModel>();

export default async function loadTestModels(paths: string[]): Promise<IModel[]> {

  const result: IModel[] = [];

  const loadPaths: string[] = [];

  for (const path of paths) {
    const resolvedPath = resolve(path);
    const model = modelCache.get(resolvedPath);
    if (!model) {
      loadPaths.push(resolvedPath);
    } else {
      result.push(model);
    }
  }

  const modelContents = await Promise.all(loadPaths.map(path => fsp.readFile(path)));

  for (const modelContent of modelContents) {
    result.push(JSON.parse(modelContent.toString('utf8')));
  }

  return result;
}
