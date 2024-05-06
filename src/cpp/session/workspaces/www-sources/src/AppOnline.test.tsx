/*
 * AppOnline.test.tsx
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

import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import { MockServerImpl, SCOPE_PREFIX } from './client/MockServerImpl';
import React from 'react';
import App from './App';
import HomepageClient from './client/HomepageClient';
import { LoadModelEvent, ServerDisconnectEvent } from './client/Events';
import { createJob, createLaunchSpec, createSession, parseSessionUrl, randHex } from './client/DataFactories';
import 'isomorphic-fetch';
import { MockServerParams } from './client/MockServer';
import { IModel, ILaunchError } from './client/Interface';
import userEvent from '@testing-library/user-event';
import { AUTO_JOIN_TRAN_DELAY } from './client/Timing';
import alert from './alerts/Alerts';

import { navigate } from './client/Navigation';
import { RStudio } from './client/Workbenches';
jest.mock('./client/Navigation');
jest.setTimeout(5000);

let PORT = 65101;

const servers: MockServerImpl[] = [];
const clients: HomepageClient[] = [];

const newServer = (params?: MockServerParams): MockServerImpl => {
  const mockServer = new MockServerImpl(params);
  servers.push(mockServer);
  return mockServer;
};

const newClient = (...args: ConstructorParameters<typeof HomepageClient>): HomepageClient => {
  const client = new HomepageClient(...args);
  clients.push(client);
  return client;
};

beforeEach(() => {
  jest.resetAllMocks();
});

afterAll(async () => {
  for (const client of clients) {
    client.disconnect();
  }

  await Promise.all(servers.map(server => {
    return server.close();
  }));
});

test('render full app with launcher model online (smoke test)', async () => {
  const mockServer = newServer();

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  return new Promise<void>(resolve => {
    const client = newClient(prefix, undefined, prefix);
    client.addEventListener('load-model', () => {
      resolve();
    });

    const output = render(<App client={ client } page="home" resumeSession="" projectId=""/>);
    output;
  });
});

test('hide auto-join indicator on session start failure', async () => {
  const mockServer = newServer({ launchDelay: 0.5, operationDelay: 0.5 });
  mockServer.onLaunchSession = () => {
    return false;
  };

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);
  const output = render(<App client={ client } page="home" resumeSession="" projectId=""/>);

  const newSession = await client.newSessionUrl({
    launch_parameters: createLaunchSpec(),
    project_id: '',
    workbench: '',
    working_directory: '~'
  }, () => { /* do nothing */ });

  // launchSession with auto-join
  await act(async () => {
    await client.launchSession({
      ...newSession
    }, createLaunchSpec(), 'k8s', RStudio, false);
  });

  await act(async () => {

    client.reloadModelNow();

    return new Promise<void>((resolve, reject) => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        try {
          expect(model.sessions.length).toBe(1);
          expect(model.sessions[0].activity_state).toBe('pending');
          resolve();
        } catch (e) {
          reject(e);
        }
      }, { once: true });
    });
  });

  expect(client.getAutoJoin()).toBe(true);
  expect(client.isSessionPendingAutoJoin(mockServer.model.sessions[0].id)).toBe(true);
  expect(output.container.querySelector('.auto-join-indicator.visible')).not.toBeNull();

  await act(async () => {
    // now fail the session out of pending
    const session = mockServer.model.sessions[0];
    session.activity_state = 'failed';

    const job = session.jobs[0];
    job.status = 'Finished';
    job.exitCode = 1;

    client.reloadModelNow();

    return new Promise<void>((resolve, reject) => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        try {
          expect(model.sessions.length).toBe(1);
          resolve();
        } catch (e) {
          reject(e);
        }
      }, { once: true });
    });
  });

  expect(client.isSessionPendingAutoJoin(mockServer.model.sessions[0].id)).toBe(false);
  expect(output.container.querySelector('.auto-join-indicator.visible')).toBeNull();

});

test('launcher protocol failure with generic error and details drop-down in the alert', async () => {
  const mockServer = newServer({ launchDelay: 0.5, operationDelay: 0.5 });
  mockServer.onLaunchSession = () => {
    return false;
  };

  mockServer.removeHandler('launch session');
  mockServer.addHandler('launch session', /job_launcher_rpc\/launch_session/, (_url, _req, res) => {
    return new Promise(resolve => {
      res.on('close', () => {
        res.destroy();
        resolve();
      });

      res.writeHead(200);
      res.end(JSON.stringify({
        'error': {
          'code': 100,
          'message': 'Error occurred while executing method',
          'error': {
            'code': 22,
            'category': 'system',
            'message': 'Invalid argument',
            'location': ''
          },
          'properties': {
            'description': 'There was an error',
            'generic launcher error': '1',
            'details': 'Invalid launcher response: more details here',
            'http status code': '400'
          }
        }
      }));
    });
  });

  mockServer.moveHandler('fallback');

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);
  const output = render(<App client={ client } page="home" resumeSession="" projectId=""/>);

  const newSession = await client.newSessionUrl({
    launch_parameters: createLaunchSpec(),
    project_id: '',
    workbench: '',
    working_directory: '~'
  }, () => { /* do nothing */ });

  // launchSession with auto-join
  let error: ILaunchError | undefined;
  await act(async () => {
    try {
      await client.launchSession({
        ...newSession
      }, createLaunchSpec(), 'k8s', RStudio, false);
    } catch (err) {
      error = err as ILaunchError;
    }
  });

  expect(error).toBeDefined();
  expect(error?.properties['generic launcher error']).toBe('1');

  let hash = '';
  act(() => {
    if (!error) { throw Error('Expected error'); }
    hash = alert({
      type: 'error',
      title: 'Session Launch Error',
      description: error.properties.description,
      details:  error.properties.details
    });
  });
  
  expect(output.container.querySelector(`#details-${hash}`)).toBeDefined();

});

test('start status stream on session launch', async () => {
  const mockServer = newServer();

  const mockStreamHandler = jest.fn(async () => { return true; });
  mockServer.addHandler('streams_mock', /\/job_launcher_rpc\/status_stream/, mockStreamHandler);

  const streamHandler = mockServer.removeHandler('streams');
  if (streamHandler) {
    mockServer.addHandler('streams', /\/job_launcher_rpc\/(output|status|resource_utilization)_stream/, streamHandler.handler); 
  }

  mockServer.moveHandler('fallback');

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);

  const newSession = await client.newSessionUrl({
    launch_parameters: createLaunchSpec(),
    project_id: '',
    workbench: '',
    working_directory: '~'
  }, () => { /* do nothing */ });

  expect(mockStreamHandler).not.toHaveBeenCalled();

  // launchSession with auto-join
  await act(async () => {
    await client.launchSession({
      ...newSession
    }, createLaunchSpec(), 'k8s', RStudio, false);
  });

  expect(mockStreamHandler).toHaveBeenCalled();

});

test('last user action triggers display refresh if stale-enough', async () => {
  // set a very high operationDelay
  const mockServer = newServer({ operationDelay: 30 });

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);

  const sessionUrl = `${prefix}/s/${SCOPE_PREFIX}${mockServer.model.empty_project_id}${randHex()}`;
  const session = createSession(mockServer.model);
  session.url = sessionUrl;
  session.activity_state = 'running';
  mockServer.model.sessions.push(session);

  const job = createJob(session);
  job.status = 'Running';
  session.jobs.push(job);
  mockServer.model.jobs.push(job);

  // verify that the last user actions list is empty
  expect(client.getLastUserActions().size).toBe(0);

  await act(async () => {
    client.reloadModelNow();

    return new Promise<void>(resolve => {
      client.addEventListener('load-model', () => {
        resolve();
      }, { once: true });
    });
  });

  await act(async () => {
    await new Promise<void>((resolve, reject) => {
      client.performSessionOp(
        'suspend',
        [ session.id ],
        () => { resolve(); },
        err => { reject(err); }
      );
    });
  });

  // verify we cached the last user action
  expect(client.getLastUserAction(session.id)?.name).toBe('suspend');

  // move the last user action to well in the past
  // so a 'load-model' event will be triggered when we poll the server
  //
  // if we do not do this, then the test will time out because
  // the 'load-model' event listener will not be fired within the time limit
  const lastUserAction = client.getLastUserAction(session.id);
  if (lastUserAction) { lastUserAction.timestamp -= 60_000; }

  let loadedModel: IModel | undefined;

  await act(async () => {
    client.reloadModelNow();

    return new Promise<void>(resolve => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        loadedModel = model;
        resolve();
      }, { once: true });
    });
  });

  // the session should still be in the same state as before,
  // because the server has not updated it yet
  expect(loadedModel?.sessions?.[0]?.activity_state).toBe('running');

});

test('session jobs array is always present - prevents edge case', async () => {
  // the edge is case the following:
  //   when the model's jobs array is populated, but none bind to any currently
  //   listed sessions. The DisplayModel will skip binding them
  //   
  //   previously this caused an error in the callback for HttpStream
  //   ensure that sending a job update through the stream does not
  //   cause anything to crash
  const mockServer = newServer();

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);

  const sessionUrl = `${prefix}/s/${SCOPE_PREFIX}${mockServer.model.empty_project_id}${randHex()}`;

  // session that has no job, which is a possible state
  // if the session starts up before the job can
  const session = createSession(mockServer.model);
  session.url = sessionUrl;
  session.id = parseSessionUrl(sessionUrl).sessionId;
  session.activity_state = 'running';
  mockServer.model.sessions.push(session);

  // job that has a session id, but session is not in the model
  const auxiliaryJob = createJob(createSession());
  auxiliaryJob.status = 'Finished';
  auxiliaryJob.exitCode = 0;
  mockServer.model.jobs.push(auxiliaryJob);

  // get the model loaded without the new session
  await act(async () => {
    client.reloadModelNow();

    return new Promise<void>(resolve => {
      client.addEventListener('load-model', () => {
        resolve();
      }, { once: true });
    });
  });

  // add the session with no job to the model
  mockServer.model.sessions.push(session);

  // have to wait for the call to start the HttpStream to complete
  await new Promise(resolve => setTimeout(resolve, 200));

  // send a job status update 
  mockServer.sendJobStatusUpdate({ jobId: auxiliaryJob.id, status: 'Finished' });

  // if there is an error thrown in the stream callback, then the entire test
  // will fail and time itself out. I guess that's just the way Jest works

  // wait to process before exiting
  await new Promise(resolve => setTimeout(resolve, 200));

});

test('session info modal automatically hides when session is removed from model', async () => {
  const mockServer = newServer();

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);

  const sessionUrl = `${prefix}/s/${SCOPE_PREFIX}${mockServer.model.empty_project_id}${randHex()}`;

  const session = createSession(mockServer.model);
  session.url = sessionUrl;
  session.id = parseSessionUrl(sessionUrl).sessionId;
  session.activity_state = 'running';
  mockServer.model.sessions.push(session);

  const job = createJob(session);
  job.status = 'Running';
  job.exitCode = 0;
  session.jobs.push(job);
  mockServer.model.jobs.push(job);

  const output = render(<App client={ client } page="home" resumeSession="" projectId=""/>);

  await act(async () => {
    client.reloadModelNow();

    return new Promise<void>(resolve => {
      client.addEventListener('load-model', () => {
        resolve();
      }, { once: true });
    });
  });

  const infoButton = output.container.querySelector(`button[aria-label="Info on ${RStudio} Session"]`);
  expect(infoButton).not.toBeNull();

  await act(async () => {
    if (infoButton) { userEvent.click(infoButton); }
  });

  // modal layer should be visible
  expect(document.querySelector('.modal-layer.visible')).not.toBeNull();

  // remove the session from the model and send a model update
  mockServer.model.sessions = [];
  await act(async () => {
    client.reloadModelNow();

    return new Promise<void>((resolve, reject) => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        try {
          expect(model.sessions.length).toBe(0);
          resolve();
        } catch (e) {
          reject(e);
        }
      }, { once: true });
    });
  });

  // modal layer should NOT be visible
  expect(document.querySelector('.modal-layer.visible')).toBeNull();

});

test('session info modal automatically updates when model refreshes', async () => {
  const mockServer = newServer();

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);

  const sessionUrl = `${prefix}/s/${SCOPE_PREFIX}${mockServer.model.empty_project_id}${randHex()}`;

  const session = createSession(mockServer.model);
  session.url = sessionUrl;
  session.id = parseSessionUrl(sessionUrl).sessionId;
  session.activity_state = 'pending';
  mockServer.model.sessions.push(session);

  const job = createJob(session);
  job.status = 'Pending';
  session.jobs.push(job);
  mockServer.model.jobs.push(job);

  const output = render(<App client={ client } page="home" resumeSession="" projectId=""/>);

  await act(async () => {
    client.reloadModelNow();

    return new Promise<void>(resolve => {
      client.addEventListener('load-model', () => {
        resolve();
      }, { once: true });
    });
  });

  const infoButton = output.container.querySelector(`button[aria-label="Info on ${RStudio} Session"]`);
  expect(infoButton).not.toBeNull();

  await act(async () => {
    if (infoButton) { userEvent.click(infoButton); }
  });

  // modal layer should be visible
  expect(document.querySelector('.modal-layer.visible')).not.toBeNull();

  // check the status tag in the Details tab -- it should say 'Pending'
  expect(document.querySelector('.modal-layer.visible [aria-labelledby^="tab-session"] .status-tag')?.textContent).toBe('Pending');

  // check the status tag in the Launcher Diagnostics tab -- it should say 'Pending'
  expect(document.querySelector('.modal-layer.visible [aria-labelledby^="tab-launcher"] .status-tag')?.textContent).toBe('Pending');

  // update the session to running and send a model update to the homepage
  session.activity_state = 'running';
  job.status = 'Running';

  await act(async () => {
    client.reloadModelNow();

    return new Promise<void>((resolve, reject) => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        try {
          expect(model.sessions.length).toBe(1);
          resolve();
        } catch (e) {
          reject(e);
        }
      }, { once: true });
    });
  });

  // modal layer should still be visible
  expect(document.querySelector('.modal-layer.visible')).not.toBeNull();

  // check the status tag in the Details tab -- it should say 'Active'
  expect(document.querySelector('.modal-layer.visible [aria-labelledby^="tab-session"] .status-tag')?.textContent).toBe('Active');

  // check the status tag in the Launcher Diagnostics tab -- it should say 'Running'
  expect(document.querySelector('.modal-layer.visible [aria-labelledby^="tab-launcher"] .status-tag')?.textContent).toBe('Running');

});

test('enable auto-join and verify navigation for new sessions', async () => {
  const mockServer = newServer({ launchDelay: 0.5, operationDelay: 0.5 });

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);

  const newSession = await client.newSessionUrl({
    launch_parameters: createLaunchSpec(),
    project_id: '',
    workbench: '',
    working_directory: '~'
  }, () => { /* do nothing */ });

  // launchSession with auto-join
  await act(async () => {
    await client.launchSession({
      ...newSession
    }, createLaunchSpec(), 'k8s', RStudio, false);
  });

  await act(async () => {

    client.reloadModelNow();

    return new Promise<void>((resolve, reject) => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        try {
          expect(model.sessions.length).toBe(1);
          expect(model.sessions[0].activity_state).toBe('pending');
          resolve();
        } catch (e) {
          reject(e);
        }
      }, { once: true });
    });
  });

  expect(client.getAutoJoin()).toBe(true);
  expect(client.isSessionPendingAutoJoin(mockServer.model.sessions[0].id)).toBe(true);

  // wait for the session to "launch"
  await act(async () => {

    client.reloadModelNow();

    return new Promise<void>((resolve, reject) => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        try {
          expect(model.sessions.length).toBe(1);
          expect(model.sessions[0].activity_state).toBe('running');
          resolve();
        } catch (e) {
          reject(e);
        }
      }, { once: true });
    });
  });

  // navigation should have been attempted but AFTER a delay
  await new Promise(resolve => setTimeout(resolve, AUTO_JOIN_TRAN_DELAY + 100));
  expect(navigate).toHaveBeenCalledWith(`${mockServer.model.sessions[0].url}?launcher=1`, expect.anything());
  

});

test('disable auto-join and verify no navigation for new sessions', async () => {
  const mockServer = newServer({ launchDelay: 0.5, operationDelay: 0.5 });

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);

  const newSession = await client.newSessionUrl({
    launch_parameters: createLaunchSpec(),
    project_id: '',
    workbench: '',
    working_directory: '~'
  }, () => { /* do nothing */ });

  // launchSession with auto-join
  await act(async () => {
    await client.launchSession({
      ...newSession
    }, createLaunchSpec(), 'k8s', RStudio, false, false, false);
  });

  await act(async () => {

    client.reloadModelNow();

    return new Promise<void>((resolve, reject) => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        try {
          expect(model.sessions.length).toBe(1);
          expect(model.sessions[0].activity_state).toBe('pending');
          resolve();
        } catch (e) {
          reject(e);
        }
      }, { once: true });
    });
  });

  expect(client.getAutoJoin()).toBe(false);
  expect(client.isSessionPendingAutoJoin(mockServer.model.sessions[0].id)).toBe(false);

  // wait for the session to "launch"
  await act(async () => {

    client.reloadModelNow();

    return new Promise<void>((resolve, reject) => {
      client.addEventListener('load-model', evt => {
        const { model } = evt as LoadModelEvent;
        try {
          expect(model.sessions.length).toBe(1);
          expect(model.sessions[0].activity_state).toBe('running');
          resolve();
        } catch (e) {
          reject(e);
        }
      }, { once: true });
    });
  });

  // navigation should have been attempted but AFTER a delay
  await new Promise(resolve => setTimeout(resolve, AUTO_JOIN_TRAN_DELAY + 100));
  expect(navigate).not.toHaveBeenCalled();
  
});

test('Server disconnect event fires when server disconnects, reconnect event also fires', async () => {
  const mockServer = newServer();

  const port = PORT++;
  const prefix = `http://localhost:${port}`;
  await mockServer.setPort(port, true);

  const client = newClient(prefix, undefined, prefix);
  const retryIntervals = [ 0, 0, 0, 0, 1.0, 1.0 ];
  
  // the logic is: if (currentTry > 3) {
  // which means index 4 triggers,
  // which means there must be 5 intervals before the final one 
  // so that we can fire one "non-severe" alert (non-modal in visuals)
  Object.assign(client, { retryIntervals });

  await act(async () => {

    client.reloadModelNow();

    const nonSevere = new Promise<void>((resolve, reject) => {
      client.addEventListener('server-disconnect', evt => {
        const { severe } = evt as ServerDisconnectEvent;
        try {
          expect(severe).not.toBe(true);
          resolve();
        } catch (err){
          reject(err);
        }
      }, { once: true });
    });

    mockServer.close();

    await nonSevere;

    // add after the 5th try has passed
    return new Promise<void>((resolve, reject) => {
      client.addEventListener('server-disconnect', evt => {
        const { severe } = evt as ServerDisconnectEvent;
        try {
          expect(severe).toBe(true);
          resolve();
        } catch (err){
          reject(err);
        }
      }, { once: true });
    });
  });

  // start listening again
  mockServer.listen();

  await act(async () => {
    return new Promise<void>((resolve, reject) => {
      client.addEventListener('server-reconnect', () => {
        try {
          // unbelievably dirty hack
          expect((client as unknown as { retryCount: number }).retryCount).toBe(retryIntervals.length - 1);
          resolve();
        } catch (err) {
          reject();
        }
      }, { once: true });
    });
  });
  
});
