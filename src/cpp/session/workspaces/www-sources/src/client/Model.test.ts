import { OfflineModel } from './Model';
import { promises as fsp } from 'fs';
import { resolve } from 'path';

import { IModel } from './Interface';

const modelData: IModel[] = [];

beforeAll(async () => {

  const modelContents = await Promise.all([ 
    fsp.readFile(resolve('./test_resources', 'launcher_model.json')),
    fsp.readFile(resolve('./test_resources', 'non_launcher_model.json')),
    fsp.readFile(resolve('./test_resources', 'r_and_vs_model.json')) 
  ]);
  for (const modelContent of modelContents) {
    modelData.push(JSON.parse(modelContent.toString('utf8')));
  }

  return;
});

test('launcher model has an RSession with active job(s)', done => {
  const model = new OfflineModel('', modelData[0]);
  model.isSessionJobActive(modelData[0].sessions[0], result => {
    try {
      expect(result).toBe(true);
      done();
    } catch (err) {
      done(err);
    }
  });
});

test('non-launcher model doesn not have any jobs', () => {
  expect(modelData[1].sessions[0].jobs).toBeUndefined();
});

test('VSCode and suspended-session model have active and inactive jobs respectively', async () => {
  const model = new OfflineModel('', modelData[0]);
  await new Promise<void>((resolve, reject) =>{
    model.isSessionJobActive(modelData[2].sessions[0], result => {
      try {
        // first RSession is suspended, job is finished
        expect(result).toBe(false);
        resolve();
      } catch (err) {
        reject(err);
      }
    });
  });
  await new Promise<void>((resolve, reject) =>{
    model.isSessionJobActive(modelData[2].sessions[1], result => {
      try {
        // VSCode Session job is active
        expect(result).toBe(true);
        resolve();
      } catch (err) {
        reject(err);
      }
    });
  });
});
