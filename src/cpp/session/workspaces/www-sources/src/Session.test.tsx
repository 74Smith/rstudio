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
import { OfflineModel } from './client/HomepageClient';

import loadTestModels from './client/TestModelLoader';

import { render } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import '@testing-library/jest-dom';
import Session from './Session';
import DisplayModel from './client/DisplayModel';

const modelData: IModel[] = [];
// let authResult: AuthResult;

beforeAll(async () => {
  // jest.useFakeTimers();

  Array.prototype.push.apply(modelData, await loadTestModels([ './test_resources/model/launcher_model.json' ]));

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
