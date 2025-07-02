/*
 * AbnormalExits.test.tsx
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

import { showAbnormalExitsAlert } from './AbnormalExits';
import { OfflineModel as HomepageClient } from '../client/HomepageClient';
import { createJob, createModel } from '../client/DataFactories';
import { Alerts } from './Alerts';

import { act, render } from '@testing-library/react';

import React from 'react';

const sessionJob = createJob();
sessionJob.exitCode = 1;

const workbenchJob = createJob();
workbenchJob.exitCode = 1;
workbenchJob.tags = [ 'rstudio-r-script', 'job-runtime-env:R' ];

test('message for 1 abnormal session exit and NO abnormal workbench job exits', () => {
  const jobs = [ sessionJob ];

  const output = render(<Alerts/>);

  act(() => {
    showAbnormalExitsAlert(new HomepageClient('', createModel()), jobs);
  });

  const alert = output.container.querySelector('div.alert-description') as HTMLDivElement;

  expect(alert.textContent?.toLowerCase().startsWith('1 session exited abnormally at')).toBe(true);

});

test('message for 1 abnormal workbench job exit and NO abnormal session exits', () => {
  const jobs = [ workbenchJob ];

  const output = render(<Alerts/>);

  act(() => {
    showAbnormalExitsAlert(new HomepageClient('', createModel()), jobs);
  });

  const alert = output.container.querySelector('div.alert-description') as HTMLDivElement;

  expect(alert.textContent?.toLowerCase().startsWith('1 workbench job exited abnormally at')).toBe(true);

});

test('message for 1 abnormal session exit and 1 abnormal workbench job exit', () => {
  const jobs = [ sessionJob, workbenchJob ];

  const output = render(<Alerts/>);

  act(() => {
    showAbnormalExitsAlert(new HomepageClient('', createModel()), jobs);
  });

  const alert = output.container.querySelector('div.alert-description') as HTMLDivElement;

  expect(alert.textContent?.toLowerCase().startsWith('1 session and 1 workbench job exited abnormally between')).toBe(true);

});

test('message for 2 abnormal session exits and 2 abnormal workbench job exits', () => {
  const jobs = [ sessionJob, workbenchJob, sessionJob, workbenchJob ];

  const output = render(<Alerts/>);

  act(() => {
    showAbnormalExitsAlert(new HomepageClient('', createModel()), jobs);
  });

  const alert = output.container.querySelector('div.alert-description') as HTMLDivElement;

  expect(alert.textContent?.toLowerCase().startsWith('2 sessions and 2 workbench jobs exited abnormally between')).toBe(true);

});
