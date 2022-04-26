import { OfflineModel } from './Model';

import { IModel } from './Interface';
import loadTestModels from './TestModelLoader';

const modelData: IModel[] = [];
// let authResult: AuthResult;

beforeAll(async () => {
  // jest.useFakeTimers();

  Array.prototype.push.apply(modelData, await loadTestModels([ 
    './test_resources/launcher_model.json',
    './test_resources/non_launcher_model.json',
    './test_resources/r_and_vs_model.json',
    './test_resources/abnormal_exits.json'
  ]));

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

test('Abnormal exits are detected correctly', () => {
  // this model has two jobs that count as abnormal
  const model = new OfflineModel('', modelData[3]);
  const abnormalExits = model.checkForAbnormalExits(modelData[3].jobs);
  
  // 101 should not be counted as abnormal
  expect(abnormalExits.length).toBe(1);
});

test('Abnormal exits are loaded correctly', () => {
  localStorage.setItem('abnormal-exits', JSON.stringify([ 'test' ]));
  // this model has two jobs that count as abnormal
  const model = new OfflineModel('', modelData[3]);

  expect(model.getAbnormalJobIds()).toEqual([ 'test' ]); 
});
