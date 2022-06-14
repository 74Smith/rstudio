/*
 * AppOnline.test.tsx
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import { MockServerImpl } from './client/MockServerImpl';
import React from 'react';
import App from './App';
import HomepageClient, { LoadModelEvent } from './client/HomepageClient';
import { createLaunchSpec } from './client/DataFactories';
import 'isomorphic-fetch';
import { MockServerParams } from './client/MockServer';

jest.mock('./client/Navigation');
jest.setTimeout(10000);

let PORT = 65100;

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
  await mockServer.setPort(PORT++, true);

  await new Promise<void>(resolve => {
    const client = newClient();
    client.addEventListener('load-model', () => {
      resolve();
    });

    const output = render(<App model={ client } page="home" resumeSession="" projectId=""/>);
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
  const output = render(<App model={ client } page="home" resumeSession="" projectId=""/>);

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
    }, createLaunchSpec(), 'k8s', 'RStudio', false);
  });

  await act(async () => {

    client.reloadModelNow();

    await new Promise<void>((resolve, reject) => {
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

    await new Promise<void>((resolve, reject) => {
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

test('start status stream on session launch', async () => {
  const mockServer = newServer();

  const mockStreamHandler = jest.fn(async () => { return true; });
  mockServer.addHandler('streams_mock', /\/job_launcher_rpc\/status_stream/, mockStreamHandler);

  const streamHandler = mockServer.removeHandler('streams');
  if (streamHandler) {
    mockServer.addHandler('streams', /\/job_launcher_rpc\/(output|status|resource_utilization)_stream/, streamHandler.handler); 
  }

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
    }, createLaunchSpec(), 'k8s', 'RStudio', false);
  });

  expect(mockStreamHandler).toHaveBeenCalled();

});

