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
