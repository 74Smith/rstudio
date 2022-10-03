/*
 * HomepageClient.test.ts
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

import { OfflineModel } from './HomepageClient';

import { IModel } from './Interface';
import loadTestModels from './TestModelLoader';
import DisplayModel from './DisplayModel';
import { enableFetchMocks } from 'jest-fetch-mock';
import { RStudio } from './Workbenches';

const modelData: IModel[] = [];
// let authResult: AuthResult;

beforeAll(async () => {
  // jest.useFakeTimers();
  enableFetchMocks();

  Array.prototype.push.apply(modelData, await loadTestModels([ 
    './test_resources/model/launcher_model.json',
    './test_resources/model/non_launcher_model.json',
    './test_resources/model/r_and_vs_model.json',
    './test_resources/model/abnormal_exits.json'
  ]));

  return;
});

test('Launcher model has an RSession with active job(s)', done => {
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

test('Non-launcher model does not have any jobs', () => {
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
  expect(abnormalExits.length).toBe(1);
});

test('Names are guaranteed to be unique even during latent posts to the server', async () => {
  // offline model will never post sessions, but it will cache user operations
  const rawModel = modelData[0];
  const model = new OfflineModel('', rawModel); 
  const displayModel = new DisplayModel(rawModel, model);

  const projectId = '1234abcd';
  const workbench = RStudio;

  fetchMock.mockResponse(JSON.stringify({ result: true }));

  // this queues a session into the lastUserActions map
  await model.launchSession({
    url: '',
    id: '1',
    project_id: projectId,
    when: Date.now(),
    name: `${RStudio} Pro Session`
  }, {
    cluster: 'Kubernetes',
    container_image: '',
    default_image: '',
    container_images: [],
    placement_constraints: [],
    queues: [],
    name: `${RStudio} Pro Session`,
    resource_limits:  []
  }, 'k8s', workbench, false);

  const nextName = displayModel.newSessionName(projectId, [ workbench ])[0];

  // this queues a second session into the lastUserActions map
  await model.launchSession({
    url: '',
    id: '2',
    project_id: projectId,
    when: Date.now(),
    name: `${RStudio} Pro Session`
  }, {
    cluster: 'Kubernetes',
    container_image: '',
    default_image: '',
    container_images: [],
    placement_constraints: [],
    queues: [],
    name: nextName,
    resource_limits:  []
  }, 'k8s', workbench, false);

  // neither of these calls will return anything, and the session map will not be cleared as a result
  expect(model.getLastUserActions().size).toBe(2);
  expect(nextName).toBe(`${workbench} Pro Session 2`);
  expect(displayModel.newSessionName(projectId, [ workbench ])[0]).toBe(`${workbench} Pro Session 3`);

});
