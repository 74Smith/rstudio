/*
 * SessionDetails.test.tsx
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

import React from 'react';

import { IModel } from '../client/Interface';
import { OfflineModel } from '../client/HomepageClient';

import loadTestModels from '../client/TestModelLoader';

import { render } from '@testing-library/react';
import '@testing-library/jest-dom';
import SessionDetails from './SessionDetails';
import DisplayModel from '../client/DisplayModel';
import Formatter from '../client/Formatter';
import { sessionStatus } from '../client/Status';

const modelData: IModel[] = [];

beforeAll(async () => {

  Array.prototype.push.apply(modelData, await loadTestModels([ './test_resources/model/launcher.json' ]));

  return;
});

test('test that SessionDetails renders the correct status text for executing', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (display: DisplayModel) => {
    try {

      const session = display.model.sessions[0];

      // session must have activity_state = 'running' in order for middle click to work
      session.activity_state = 'running';

      // this will change the title to 'Executing,' which is different
      // from the name 'running'
      session.executing = true;

      const status = sessionStatus(session);

      const output = render(<SessionDetails session={ session }/>);
      
      const statusTag = output.container.querySelector('.status-tag');

      if (!statusTag) { throw Error('status tag not found'); }

      expect(statusTag.innerHTML).toBe('Executing');
      expect(statusTag.innerHTML).toBe(status.title);

      expect(statusTag.innerHTML).not.toBe('running');
      expect(status.name).toBe('running');

      done();
    } catch (err) {
      done(err);
    }

  };
  model.beginPoll(callback);
});

test('test that SessionDetails renders the correct status text for suspended', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (display: DisplayModel) => {
    try {

      const session = display.model.sessions[0];

      // session must have activity_state = 'running' in order for middle click to work
      session.activity_state = 'suspended';

      // this will change the title to 'Executing,' which is different
      // from the name 'running'
      session.suspend_size = 65535;

      const formatter = new Formatter();
      formatter.apply([ session ], 'suspend_size', formatter.formatSize());

      const status = sessionStatus(session);

      const output = render(<SessionDetails session={ session }/>);
      
      const statusTag = output.container.querySelector('.status-tag');

      if (!statusTag) { throw Error('status tag not found'); }

      expect(statusTag.innerHTML).toBe('Suspended (64 KB)');
      expect(statusTag.innerHTML).toBe(status.title);

      expect(statusTag.innerHTML).not.toBe('suspended');
      expect(status.name).toBe('suspended');

      done();
    } catch (err) {
      done(err);
    }

  };
  model.beginPoll(callback);
});
