/*
 * SessionInfo.test.tsx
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
import SessionInfo  from './SessionInfo';

import { IModel } from './client/Interface';
import { OfflineModel } from './client/HomepageClient';

import loadTestModels from './client/TestModelLoader';

import { fireEvent, render } from '@testing-library/react';
import '@testing-library/jest-dom';

// disable the artificial auth and online tests for now. They will be used later
// import artificialAuth, { AuthResult, teardown } from './client/artificial_auth';
// import DisplayModel from 'client/DisplayModel';

const modelData: IModel[] = [];
// let authResult: AuthResult;

beforeAll(async () => {
  
  Array.prototype.push.apply(modelData, await loadTestModels([ 
    './test_resources/model/launcher.json',
    './test_resources/model/jupyter.json' 
  ]));

  return;
});

test('render session info for session 1 of launcher model', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = () => {
    const sessionInfoProps = { 
      remote: model,
      onDismiss: () => {
        done();
      },
      visible: true,
      session: modelData[0].sessions[0]
    };
    const output = render(<SessionInfo { ...sessionInfoProps } />);

    const tabs = output.queryAllByRole('tab');
    // there is a job on this model, so the tab for it should render
    expect(tabs.length).toBe(2);

    fireEvent.click(tabs[1]);

    expect(tabs[1].className).toMatch(/tab-title active/);

    // check that the Running badge is present. 
    // This has to be at the document level because the modal renders a portal
    expect(document.querySelector('div.job-status.Running')).toBeTruthy();

    fireEvent.keyUp(window, { key: 'Escape', code: 'Escape' });
  };
  model.beginPoll(callback);
});

test('render session info for jupyter model and verify Last Used is NOT visible', done => {
  const model = new OfflineModel('', modelData[1]);
  const callback = () => {
    const sessionInfoProps = { 
      remote: model,
      onDismiss: () => {
        done();
      },
      visible: true,
      session: modelData[1].sessions[0]
    };
    const output = render(<SessionInfo { ...sessionInfoProps } />);

    // for this model, "Last Used" is not defined. Therefore, the UI should
    // skip rendering that field entirely. Expect that the query operation
    // returns null when searching for 'last used'
    const lastUsed = output.queryByText(content => content.toLowerCase().startsWith('last used'));
    expect(lastUsed).toBeNull();

    fireEvent.keyUp(window, { key: 'Escape', code: 'Escape' });
  };
  model.beginPoll(callback);
});

test('ensure that the tab identifiers remain constant', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = () => {
    const sessionInfoProps = { 
      remote: model,
      onDismiss: () => {
        done();
      },
      visible: true,
      session: modelData[0].sessions[0]
    };
    render(<SessionInfo { ...sessionInfoProps } />);

    // these selectors come directly from the rstudio_server_pro/pages/Homepage.py file
    // in the rstudio-ide-automation repo
    // This has to be at the document level because the modal renders a portal
    const sessionTab = document.querySelector('[id*="tabpanel-session"]');
    const launcherTab = document.querySelector('[id*="tabpanel-launcher"]');
    
    expect(sessionTab).toBeTruthy();
    expect(launcherTab).toBeTruthy();

    fireEvent.keyUp(window, { key: 'Escape', code: 'Escape' });
  };
  model.beginPoll(callback);
});
