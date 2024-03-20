/*
 * Session.test.tsx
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

import { IModel } from 'client/Interface';
import { OfflineModel } from '../client/HomepageClient';

import loadTestModels from '../client/TestModelLoader';

import { render } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import '@testing-library/jest-dom';
import Session from './Session';
import DisplayModel from '../client/DisplayModel';

const modelData: IModel[] = [];
// let authResult: AuthResult;

beforeAll(async () => {
  // jest.useFakeTimers();

  Array.prototype.push.apply(modelData, await loadTestModels([ './test_resources/model/launcher.json' ]));

  return;
});

test('test that title link can be clicked and causes a navigation, middle click causes new tab', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (display: DisplayModel) => {
    try {

      const session = display.model.sessions[0];

      // session must have activity_state = 'running' in order for middle click to work
      session.activity_state = 'running';

      const onQuit = jest.fn();
      const onNavigate = jest.fn();
      const onSuspend = jest.fn();
      const onRelabel = jest.fn();
      const onInfo = jest.fn();
      const output = render(<Session
        session={ session }
        key={ session.id }
        remote={ model }
        launcher={ true }
        onQuit={ onQuit }
        onNavigate={ onNavigate }
        onSuspend={ onSuspend }
        onRelabel={ onRelabel }
        onInfo={ onInfo }
      />);

      const link = output.container.querySelector('a[rstudio-session-link]') as HTMLAnchorElement;

      expect(link.getAttribute('href')).toBe(session.url);

      // middle click should not navigate the current window, it should NOT propagate to the base element either
      userEvent.click(link, { button: 1 }); 
      expect(onNavigate).not.toHaveBeenCalled();

      // this should still attempt to nav the window
      userEvent.click(link, { button: 0 }); 
      expect(onNavigate).toHaveBeenCalled();

      done();
    } catch (err) {
      done(err);
    }

  };
  model.beginPoll(callback);
});

test('session displays all available info for current active job', done => {
  const newModelData = JSON.parse(JSON.stringify(modelData[0])) as typeof modelData[0];

  newModelData.sessions[0].jobs[0].status = 'running';
  newModelData.sessions[0].jobs[0].cluster = 'Kubernetes';
  newModelData.sessions[0].jobs[0].queues = [ 'queue' ];
  newModelData.sessions[0].jobs[0].host = 'host';
  newModelData.sessions[0].jobs[0].resourceProfile = 'resource-profile';
  newModelData.sessions[0].jobs[0].container = { image: 'image' };
  newModelData.sessions[0].launch_parameters.aws_role = 'aws-role';
  newModelData.sessions[0].launch_parameters.databricks_instance = 'datbricks-instance';
  newModelData.sessions[0].launch_parameters.snowflake_role = 'snowflake-role';

  const model = new OfflineModel('', newModelData);
  const callback = async (display: DisplayModel) => {
    try {

      const session = display.model.sessions[0];

      // session must have activity_state = 'running' in order for middle click to work
      session.activity_state = 'running';

      const onQuit = jest.fn();
      const onNavigate = jest.fn();
      const onSuspend = jest.fn();
      const onRelabel = jest.fn();
      const onInfo = jest.fn();
      const output = render(<Session
        session={ session }
        key={ session.id }
        remote={ model }
        launcher={ true }
        onQuit={ onQuit }
        onNavigate={ onNavigate }
        onSuspend={ onSuspend }
        onRelabel={ onRelabel }
        onInfo={ onInfo }
      />);

      const labels = Array.from(output.container.querySelectorAll('.job-summary-label'))
        .map(el => el.textContent?.replaceAll(String.fromCharCode(160), ' '));
      const values = Array.from(output.container.querySelectorAll('.job-summary-value'));
      expect(labels.length).toBeGreaterThanOrEqual(8);
      expect(values.length).toBeGreaterThanOrEqual(8);

      const expectedLabels = [
        'Cluster:',
        'Job ID:',
        'Queue:',
        'Host:',
        'Image:',
        'AWS Role:',
        'Databricks Workspace:',
        'Snowflake Role:',
        'Resource Profile:'
      ];

      for (const expectedLabel of expectedLabels) {
        try {
          expect(labels.find(lbl => lbl?.startsWith(expectedLabel))).toBeDefined();
        } catch (err) {
          new Error(`\x1b[031mlabel for "${expectedLabel}" not found\x1b[0m\n${(err as Error).message}`);
        }
      }

      done();
    } catch (err) {
      done(err);
    }

  };
  model.beginPoll(callback);
});
