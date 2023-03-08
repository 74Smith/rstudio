/*
 * AppOffline.test.tsx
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
import App from './App';

import { IModel, INewSession } from './client/Interface';
import { FoundAbnormalExitsEvent, SetPendingAutoJoinEvent } from './client/Events';
import { OfflineModel } from './client/HomepageClient';
import Formatter from './client/Formatter';

import loadTestModels from './client/TestModelLoader';

import { fireEvent, render } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { act } from 'react-dom/test-utils';
import '@testing-library/jest-dom';

import { navigate } from './client/Navigation';
import { RStudio } from './client/Workbenches';
jest.mock('./client/Navigation');

// disable the artificial auth and online tests for now. They will be used later
// import artificialAuth, { AuthResult, teardown } from './client/artificial_auth';
// import DisplayModel from 'client/DisplayModel';

const modelData: IModel[] = [];
// let authResult: AuthResult;

beforeAll(async () => {
  // jest.useFakeTimers();

  Array.prototype.push.apply(modelData, await loadTestModels([ 
    './test_resources/model/launcher.json',
    './test_resources/model/non_launcher.json',
    './test_resources/model/r_and_vs.json',
    './test_resources/model/jupyter.json',
    './test_resources/model/abnormal_exits.json'
  ]));

  return;
});

afterAll(async () => {
  // await teardown();
});

beforeEach(() => {
  jest.resetAllMocks();

  Range.prototype.getBoundingClientRect = jest.fn(() => {
    return {
      x: 0,
      y: 0,
      width: 0,
      height: 0,
      top: 0,
      right: 0,
      bottom: 0,
      left: 0,
      toJSON: jest.fn()
    };
  });
});

test('render full app with launcher model', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async () => {
    try {
      const output = render(<App client={ model } page="home" resumeSession="" projectId="" />);

      // this model should only ever have one single session
      expect(output.queryAllByText(`${RStudio} Pro Session`).length).toBe(1);

      // check that the session has rendered all the elements that it needs to
      // created date
      let matchString = `created: ${new Formatter().formatTime()(modelData[0].sessions[0].created)}`;
      const submissionTimeLabel = output.getByText(matchString);
      expect(submissionTimeLabel).toBeTruthy();

      // check that the output is actually the date string we expected, and not
      // just whatever the formatter has produced.
      // this might fail based on locale...
      expect(submissionTimeLabel.textContent === 'created: 11/12/2021' ||
             submissionTimeLabel.textContent === 'created: 12/11/2021' || 
             submissionTimeLabel.textContent === 'created: 2021-11-12').toBeTruthy();

      // last-used date
      matchString = `last used: ${new Formatter().formatTime()(modelData[0].sessions[0].last_used)}`;
      expect(output.getByText(matchString)).toBeTruthy();

      const infoButton = output.container.querySelector(`button[aria-label="Info on ${RStudio} Pro Session"]`);
      // session should render with an "Info" button
      expect(infoButton).toBeTruthy();

      if (infoButton) {
        act(() => {
          userEvent.click(infoButton);
        });

        try {
          const h4 = output.getAllByRole('heading').find(h => h.className ==='modal-title');
          expect(h4?.textContent).toBe(`${RStudio} Pro Session`);
          done();
        } catch (err) {
          done(err);
        }

      } else {
        done(Error('info button not found'));
      }
    } catch (err) {
      done(err);
    }
  };
  model.beginPoll(callback);
});

test('test that only one unique modal can be (effectively) visible at a time', done => {
  // this is done by clicking on "info" and "rename" immediately
  // A user cannot normally do this (apparently sometimes they can), but this case
  // should still be handled. Modals only allow one modal to be visible at a time
  const model = new OfflineModel('', modelData[0]);
  const callback = async () => {
    const output = render(<App client={ model } page="home" resumeSession="" projectId="" />);
    const infoButton = output.container.querySelector(`button[aria-label="Info on ${RStudio} Pro Session"]`);
    const renameButton = output.container.querySelector(`button[aria-label="Rename ${RStudio} Pro Session"]`);
    if (infoButton && renameButton) {

      // ultra-hack to get the visibility timer to work properly without triggering
      // a state exception because it was not wrapped by 'act'
      await act(() => {
        userEvent.click(infoButton);

        // immediately click the other button to invoke another unique modal
        userEvent.click(renameButton);
        return new Promise(resolve => setTimeout(() => { resolve(); }, 200));
      });

      try {
        expect(document.querySelectorAll('div.rstudio-modal.modal-layer > div.modal-dialog').length).toBe(1);
        expect(document.querySelector('h4.modal-title')?.textContent).toBe('Rename Session');
        done();
      } catch (err) {
        done(err);
      }

    } else {
      done(Error('info button and rename button not found'));
    }
  };
  model.beginPoll(callback);
});

test('test that suspended, non-launcher R sessions will navigate the window when clicked', done => {
  // non-launcher R-sessions do not have a concept of "resuming," so we just
  // listen for a window navigation attempt when the user clicks on the session
  // information.
  const model = new OfflineModel('', modelData[1]);
  const callback = async () => {
    const output = render(<App client={ model } page="home" resumeSession="" projectId="" />);

    // look for the navigable element, which has the onClick event listener 
    const sessionItem = output.getByLabelText('(Home)')?.querySelector?.('.listItem.navigable');
    if (!sessionItem) {
      done(Error('could not locate the session item to click on'));
      return;
    }

    fireEvent.click(sessionItem);
   
    try {
      expect(navigate).toHaveBeenCalledWith(modelData[1].sessions[0].url, expect.anything());
    } catch (err) {
      done(err);
      return;
    }

    done();
  };
  model.beginPoll(callback);
});

test('test that non-R sessions will navigate the window when clicked, suspended R sessions show "Resume Session" modal', done => {
  // non-R-sessions (like VSCode) do not have a concept of suspending or
  // resuming. They should simply attempt to navigate to the url when clicked
  // without displaying any kind of resume dialog
  const model = new OfflineModel('', modelData[2]);
  Object.defineProperties(window, {
    launcherUi: {
      value: jest.fn()
    },
    ShowClusterType: {
      value: {
        All: 'all',
        Interactive: 'interactive',
        NonInteractive: 'non-interactive'
      }
    }
  });
  const callback = async () => {
    const output = render(<App client={ model } page="home" resumeSession="" projectId="" />);
    
    // look for the navigable element, which has the onClick event listener 
    let sessionItem = output.getByLabelText('VS Code Session')?.querySelector?.('.listItem.navigable');
    if (!sessionItem) {
      done(Error('could not locate the VSCode session item to click on'));
      return;
    }

    fireEvent.click(sessionItem);
   
    try {
      expect(navigate).toHaveBeenCalledWith(modelData[2].sessions[1].url, expect.anything());
    } catch (err) {
      done(err);
      return;
    }

    // get the RStudio Pro session
    sessionItem = output.getByLabelText(`${RStudio} Pro Session`)?.querySelector?.('.listItem.navigable');
    if (!sessionItem) {
      done(Error(`could not locate the ${RStudio} Pro session item to click on`));
      return;
    }

    act(() => {
      // null check required by ts even though it's already done previously
      if (sessionItem) {
        userEvent.click(sessionItem);
      }
    });

    try {
      expect(navigate).not.toHaveBeenCalledWith(modelData[2].sessions[0].url);

      // check that the modal for Resume Session was opened
      const h4 = output.getAllByRole('heading').find(h => h.className ==='modal-title');
      expect(h4?.textContent).toBe('Resume Session');
    } catch (err) {
      done(err);
      return;
    }

    done();

  };
  model.beginPoll(callback);
});

test('test that an alert appears for the abnormal exits model', done => {
  const model = new OfflineModel('', modelData[4]);
  const callback = async () => {
    const output = render(<App client={ model } page="home" resumeSession="" projectId="" />);

    await act(() => {
      return new Promise(resolve => {
        const jobs = model.checkForAbnormalExits(modelData[4].jobs);
        model.setAbnormalJobIds(jobs.map(job => job.id));
        model.addEventListener('found-abnormal-exits', () => {
          resolve();
        });
        model.dispatchEvent(new FoundAbnormalExitsEvent(jobs));
      });
    });

    const alert = output.container.querySelector('div[data-hash="abnormal-exits"]');

    try {
      expect(alert).not.toBeNull();
      expect(alert?.textContent?.toLowerCase()).toContain('1 session exited abnormally at');

      // check that sending to local storage works properly
      expect(localStorage.getItem('abnormal-exits')).toBeNull();

      const dismissButton = alert?.querySelector('button.dismiss.btn-primary');
      act(() => {
        if (!dismissButton) { return; }
        userEvent.click(dismissButton);
      });

      expect(JSON.parse(localStorage.getItem('abnormal-exits') || '[]'))
        .toEqual([ 'S3ViZXJuZXRlczpzZXNzaW9uLTBkYTI5M2M5YWI1YTcxZmMyMmZkMC1rOHMtLS12cy1jb2RlLXNlc3Npb24tdjZxZHM=' ]);
  
      done();
    } catch (err) {
      done(err);
    }

  };
  model.beginPoll(callback);
});

test('test the alerts for pending auto join', done => {
  // this only checks that the event listener is enabled, and that the
  // display logic of the alert is correct. It does not run any
  // back-end logic on the model itself.
  const model = new OfflineModel('', modelData[0]);
  const callback = async () => {
    const output = render(<App client={ model } page="home" resumeSession="" projectId="" />);

    const newSession: INewSession = {
      url: 'http://localhost',
      id: '1234',
      project_id: '1234',
      when: Date.now(),
      name: `${RStudio} Pro Session`
    };

    // check that the alert appears when this event is fired and the
    // newSession is less than 10 seconds old
    await act(() => {
      return new Promise(resolve => {
        model.addEventListener('set-pending-auto-join', () => {
          resolve();
        }, { once: true });
        model.dispatchEvent(new SetPendingAutoJoinEvent(newSession));
      });
    });

    const alert = output.container.querySelector('div[data-hash="auto-join-session"]');

    try {
      expect(alert).not.toBeNull();
      expect(alert?.textContent?.toLowerCase()).toContain(`"${RStudio.toLowerCase()} pro session" will be auto-joined when ready.`);
    } catch (err) {
      done(err);
      return;
    }

    // check that the alert changes text/appearance if the
    // newSession is greater than 10 seconds and less than 30 seconds old
    newSession.when = Date.now() - 11_000;
    await act(() => {
      return new Promise(resolve => {
        model.addEventListener('set-pending-auto-join', () => {
          resolve();
        }, { once: true });
        model.dispatchEvent(new SetPendingAutoJoinEvent(newSession));
      });
    });

    try {
      expect(alert).not.toBeNull();
      expect(alert?.textContent?.toLowerCase()).toContain('session is taking slightly longer than usual');
      expect(alert?.textContent).toContain('(11 s)');
    } catch (err) {
      done(err);
      return;
    }

    // check that the alert changes text/appearance if the
    // newSession is greater than 30 seconds old
    // using 121 s to also test that time formatter works
    newSession.when = Date.now() - 121_000;
    await act(() => {
      return new Promise(resolve => {
        model.addEventListener('set-pending-auto-join', () => {
          resolve();
        }, { once: true });
        model.dispatchEvent(new SetPendingAutoJoinEvent(newSession));
      });
    });

    try {
      expect(alert).not.toBeNull();
      expect(alert?.textContent?.toLowerCase()).toContain('session is taking much longer than usual');
      expect(alert?.textContent).toContain('(2 m)');
      done();
    } catch (err) {
      done(err);
      return;
    }

  };
  model.beginPoll(callback);
});

// disable the artificial auth and online tests for now. They will be used later
/*
test('online test', async () => {

  const { signInData } = authResult;
  const { url, csrf } = signInData;

  const model = new Model(url, csrf);

  [
    `rs-csrf-token=${csrf}`,
    `user-id=${signInData.userId.unparsed}`,
    `user-list-id=${signInData.userListId.unparsed}`,
    'persist-auth=0'
  ].forEach(cook => {
    // this is so weird, but this is how this is supposed to work
    // when setting multiple cookies
    document.cookie = cook;
  });

  await new Promise<void>(resolve => {
    const callback = (display: DisplayModel) => {
      console.log(display);
      resolve();
    };

    model.beginPoll(callback);
  });

});
*/
