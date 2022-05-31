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
import { render } from '@testing-library/react';
import { MockServerImpl } from './client/MockServerImpl';
import React from 'react';
import App from './App';
import HomepageClient, { LoadModelEvent } from './client/HomepageClient';

jest.mock('./client/Navigation');

const mockServer = new MockServerImpl();

beforeAll(async () => {
  // jest.useFakeTimers();
  
  await mockServer.listen(65100);
});

afterAll(async () => {
  await mockServer.close();
});

beforeEach(() => {
  jest.resetAllMocks();
});

test('render full app with launcher model', done => {
  const client = new HomepageClient();
  client.addEventListener('load-model', evt => {
    const { model } = evt as LoadModelEvent;
    console.dir(model);
    client.disconnect();
    done();
  });

  const output = render(<App model={ client } page="home" resumeSession="" projectId=""/>);
  output;
});

