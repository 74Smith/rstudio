/*
 * LaunchModal.test.tsx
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
import React from 'react';
import { promises as fsp } from 'fs';
import path from 'path';
import { OfflineModel } from '../client/HomepageClient';
import { IModel } from '../client/Interface';
import loadTestModels from '../client/TestModelLoader';
import { RenderResult, act, render } from '@testing-library/react';
import { LauncherDialog, LauncherDialogProps } from './LauncherDialog';
import userEvent from '@testing-library/user-event';
import { JupyterLab, JupyterNotebook, RStudio, VSCode, Workbenches } from '../client/Workbenches';
import LauncherClient from './LauncherClient';
import { InfoResult } from './LauncherModel';

const modelData: IModel[] = [];

const PORT = 65100;
const URL_PREFIX = `http://localhost:${PORT}`;
const WORKBENCHES = [ ...Workbenches ];

const DEFAULT_NAMES = WORKBENCHES.map(workbench => `${workbench} Session`);

URL_PREFIX;

async function loadLauncherGetInfo(fileName: string): Promise<InfoResult> {
  const resolvedPath = path.resolve('./test_resources/get_info/', fileName);
  return JSON.parse(await fsp.readFile(resolvedPath, 'utf8')) as InfoResult;
}

async function testModal(defaultParams: Partial<LauncherDialogProps>, info: InfoResult) {
  const homepageClient = new OfflineModel('', modelData[0]);
  const params: LauncherDialogProps = {
    remote: homepageClient,
    workbenches: [ ...WORKBENCHES ],
    defaultNames: [ ...DEFAULT_NAMES ],
    visible: true,
    ...defaultParams
  };

  const launcherClient = params.launcherClient || new LauncherClient({ homepageClient });
  params.launcherClient = launcherClient;
  launcherClient.aws.fetchedCredentials = true;
  launcherClient.databricks.fetchedCredentials = true;
  launcherClient.snowflake.fetchedCredentials = true;

  const copiedInfo = JSON.parse(JSON.stringify(info));
  launcherClient.getInfo = async () => {
    launcherClient.postProcessInfo(copiedInfo);
    return copiedInfo;
  };

  const loadedInfo = params.launcherClient.waitFor('info-updated');

  let output: RenderResult | undefined;
  await act(async () => {
    output = render(
      <LauncherDialog
        { ...params }
      />
    );
    await loadedInfo;
  });

  return output;
}

beforeAll(async () => {
  Array.prototype.push.apply(modelData, await loadTestModels([ 
    './test_resources/model/launcher_kubernetes.json',
    './test_resources/model/no_workbenches.json',
    './test_resources/model/lsf.json'
  ]));

  Object.defineProperty(Array.prototype, 'with', {
    value: function <T>(index: number, value: T) {
      const newArray = [ ...this ];
      newArray[index] = value;
      return newArray;
    }
  });
});

beforeEach(() => {
  window.localStorage.clear();
});

test('launcherUi correctly selects image if default_image and last_used are the same', async () => {
  
  const defaultImage = 'test-image1';
  const modifiedModel = JSON.parse(JSON.stringify(modelData[0])) as IModel;
  modifiedModel.sessions[0].launch_parameters.container_image = defaultImage;
  modifiedModel.sessions[0].launch_parameters.default_image = defaultImage;
  const remote = new OfflineModel('', modifiedModel);
  const launcher = new LauncherClient({ homepageClient: remote });
  launcher.getLastUsedImages = () => {
    return {
      'Kubernetes': defaultImage
    };
  };

  const info = await loadLauncherGetInfo('r_and_vs_kubernetes.json');
  info.clusters[0].defaultImage = defaultImage;

  const output = await testModal({
    remote,
    workbench: RStudio,
    launcherClient: launcher
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const imageField = document.querySelector<HTMLSelectElement>('#rstudio_label_image');
  if (!imageField) {
    throw Error('no image field found');
  }

  // there is no (current) when creating a new session
  // the image field should select this image and append (default) to it
  expect(imageField.value).toBe(defaultImage);
});

test('launcherUi uses container_image instead of default_image, container_image at index 0', async () => {

  const info = await loadLauncherGetInfo('r_and_vs_kubernetes.json');
  const session = modelData[0].sessions[0];

  const output = await testModal({
    remote: new OfflineModel('', modelData[0]),
    workbenches: [ session.workbench ],
    workbench: session.workbench,
    defaultNames: [ session.display_name ],
    session
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const imageField = document.querySelector<HTMLSelectElement>('#rstudio_label_image');
  if (!imageField) { throw Error('no image field found'); }

  expect(document.querySelector('#rstudio_label_image > option[value="test-image3"]')).not.toBe(null);

  // the first item in the list should be the same as the container_image
  expect((imageField.children[0] as HTMLOptionElement).value).toBe('test-image3');

  // a (current) hint should be appended to the display of this option
  expect((imageField.children[0] as HTMLOptionElement).textContent).toBe('test-image3 (current)');
  expect(imageField.value).toBe('test-image3');
});

test('launcherUi uses default_image when unknown images are not allowed', async () => {

  const info = await loadLauncherGetInfo('no_unknown_images.json');
  const session = modelData[0].sessions[0];

  const output = await testModal({
    remote: new OfflineModel('', modelData[0]),
    workbenches: [ session.workbench ],
    workbench: session.workbench,
    defaultNames: [ session.display_name ],
    session
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const imageField = document.querySelector<HTMLSelectElement>('#rstudio_label_image');
  if (!imageField) {
    throw new Error('no image field found');
  }

  // for unknown images not allowed, the "test-image3" is not included,
  // so it SHOULD be null when queried
  expect(document.querySelector('#rstudio_label_image option[value="test-image3"]')).toBe(null);

  const defaultImageValue = info.clusters[0].defaultImage;

  // the first item in the list should be the default image for 
  // the only cluster in this get_info result
  // the update that groups images into opt groups requires an extra query
  const firstOption = imageField.querySelector<HTMLOptionElement>('optgroup > option');
  expect(firstOption?.value).toBe(defaultImageValue);

  // images now have their prefixes stripped in the textContent:
  // rstudio/r-session-complete-preview:centos7-2022.02.0-443.pro2 -> r-session-complete-preview:centos7-2022.02.0-443.pro2
  // a (default) hint should be appended to the display of this option
  expect(firstOption?.textContent).toBe(`${defaultImageValue.replace(/^\w+\//, '')} (default)`);
  expect(imageField.value).toBe(defaultImageValue);

});

test('launcherUi can handle zero available images for a cluster', async () => {

  const info = await loadLauncherGetInfo('no_session_images.json');
  const session = modelData[0].sessions[0];

  const output = await testModal({
    remote: new OfflineModel('', modelData[0]),
    workbenches: [ session.workbench ],
    workbench: session.workbench,
    defaultNames: [ session.display_name ],
    session
  }, info);
  if (!output) { throw Error('output failed to render'); }
  const imageField = document.querySelector<HTMLDivElement>('#rstudio_label_image');

  if (!imageField) {
    throw Error('no image field found');
  }

  // according to this particular model, there are no availableImages to select
  // The UI should present a fixed value with the default image of the default workbench (Which is RStudio)
  expect(imageField.textContent).toBe(info.workbenches[RStudio].default_image);
});

function checkStartButtonDisabled(document: Document): boolean {
  const startButtonEl = document.querySelector('#modalOkBtn');
  const autoJoinButtonEl = document.querySelector('#modal-auto-join-button');
  if (!startButtonEl || !autoJoinButtonEl) { return false; }


  return Array.from(startButtonEl.classList).includes('disabled') && 
    Array.from(autoJoinButtonEl.classList).includes('disabled');
}

test('no launcher options appear when no workbench is selected', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const output = await testModal({
    remote: new OfflineModel('', modelData[0])
  }, info);
  if (!output) { throw Error('output failed to render'); }

  expect(document.querySelector('#rstudio_label_cluster')).toBeNull();
  expect(document.querySelector('#rstudio_label_cluster_options')).toBeNull();

  expect(checkStartButtonDisabled(document)).toBe(true);

});

test('launcher switches images after user has manually changed name', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    workbench: Object.keys(info.workbenches).at(0)
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const workbenchSelector = document.querySelector<HTMLDivElement>('div[data-active-workbench]');             
  const nameField = document.querySelector<HTMLInputElement>('#rstudio_label_session_name');

  if (!workbenchSelector) { throw Error('no workbench selector found'); }
  if (!nameField) { throw Error('no session name input field found'); }

  await act(async () => {
    const onSpec = launcherClient.waitFor('spec-updated');
    launcherClient.setName('Custom Name');
    await onSpec;
  });

  for(let c = 0; c < workbenchSelector.children.length; c++) {
    const workbenchButton = workbenchSelector.children[c] as HTMLDivElement;
    let workbenchValue = '';
    await act(async () => {
      const setWorkbench = launcherClient.waitFor('set-workbench');
      userEvent.click(workbenchButton);
      workbenchValue = (await setWorkbench)[0];
    });
    const imageField = document.querySelector('#rstudio_label_image') as HTMLElement;

    // user manually changed name, so it should never change
    expect(nameField.value).toBe('Custom Name');

    switch(workbenchValue) {
    case RStudio:
      expect(imageField.textContent).toBe('rstudio-image (default)');
      break;
    case JupyterNotebook:
    case JupyterLab:
      expect(imageField.textContent).toBe('jupyter-image');
      break;
    case VSCode:
      expect(imageField.textContent).toBe('vscode-image');
      break;
    }
  }
});

test('launcher switches images and auto-generates names', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    workbench: Object.keys(info.workbenches).at(0)
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const workbenchSelector = document.querySelector<HTMLDivElement>('div[data-active-workbench]');             
  const nameField = document.querySelector<HTMLInputElement>('#rstudio_label_session_name');

  if (!workbenchSelector) { throw Error('no workbench selector found'); }
  if (!nameField) { throw Error('no session name input field found'); }

  for(let c = 0; c < workbenchSelector.children.length; c++) {
    const workbenchButton = workbenchSelector.children[c] as HTMLDivElement;
    let workbenchValue = '';
    await act(async () => {
      const setWorkbench = launcherClient.waitFor('set-workbench');
      userEvent.click(workbenchButton);
      workbenchValue = (await setWorkbench)[0];
    });
    const imageField = document.querySelector('#rstudio_label_image') as HTMLElement;

    expect(nameField.value).toBe(`${workbenchValue} Session`);

    switch(workbenchValue) {
    case RStudio:
      expect(imageField.textContent).toBe('rstudio-image (default)');
      break;
    case JupyterNotebook:
    case JupyterLab:
      expect(imageField.textContent).toBe('jupyter-image');
      break;
    case VSCode:
      expect(imageField.textContent).toBe('vscode-image');
      break;
    }
  }

});

test('launcher displays a message when all workbenches are disabled', async () => {
  // Take the model without workbenches
  const info = await loadLauncherGetInfo('no_workbenches.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    workbenches: undefined
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const expectedMessage = 'All types of sessions are disabled in the Posit Workbench configuration. Please contact your system administrator for assistance.';
  const workbenchSelector = document.querySelector('div.workbench-selection') as HTMLDivElement; 

  expect(workbenchSelector.textContent).toBe(expectedMessage);

  expect(checkStartButtonDisabled(document)).toBe(true);

});

describe('launcher displays correct message when a workbench is disabled', () => {
  test.each([
    { workbench: JupyterLab,       lang: 'Jupyter',     url: 'https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html' },
    { workbench: JupyterNotebook,  lang: 'Jupyter',     url: 'https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html' },
    { workbench: RStudio, lang: 'R',           url: 'https://docs.posit.co/resources/install-r/' },
    { workbench: VSCode,           lang: 'code-server', url: 'https://docs.posit.co/ide/server-pro/vscode_sessions/installation.html' }
  ])('when $workbench session components are missing', async ({ workbench, lang, url }) => {
    const info = await loadLauncherGetInfo('missing_components.json');

    const remote = new OfflineModel('', modelData[0]);
    const launcherClient = new LauncherClient({ homepageClient: remote });

    const output = await testModal({
      remote,
      launcherClient,
      workbench
    }, info);
    if (!output) { throw Error('output failed to render'); }

    const workbenchName = workbench === RStudio ? 'RStudio Pro' : workbench;

    const errorEl = document.querySelector('#launcher-lang-error') as HTMLElement;
    expect(errorEl).toHaveTextContent(`${workbenchName} Sessions cannot be started because a necessary dependency is not installed: ${lang}.`);
    expect(errorEl).toHaveTextContent('Please contact your system administrator for assistance.');
    expect(errorEl).toHaveTextContent(`More details about installing ${lang} can be found here.`);

    const hrefEl = errorEl.querySelector('a') as HTMLAnchorElement;
    expect(hrefEl).toHaveAttribute('href', url);

    expect(checkStartButtonDisabled(document)).toBe(true);

  });
});

test('the Cluster widget is visible only when multiple Launcher clusters are available', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    workbench: undefined
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const workbenchSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;

  // Multiple clusters are available for RStudio Pro, so the cluster
  // dialog should be visible.
  userEvent.click(workbenchSelector.children[0] as HTMLDivElement);

  expect(document.querySelector('#rstudio_label_cluster') as HTMLSelectElement).not.toBeNull();

  // But only one cluster is available for VS Code, so the cluster dialog
  // should be hidden.
  await act(async () => {
    const setWorkbench = launcherClient.waitFor('set-workbench'); 
    userEvent.click(workbenchSelector.children[3] as HTMLDivElement);
    await setWorkbench;
  });

  expect(document.querySelector('#rstudio_label_cluster') as HTMLSelectElement).toBeNull();

});

test('using resource profiles changes the behaviour of resource inputs', async () => {
  const info = await loadLauncherGetInfo('resource_profiles.json');
  const output = await testModal({
    // we must set an active workbench here in order to display options
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const profileSelect = document.querySelector('#rstudio_label_resource_profile') as HTMLSelectElement;
  const memoryInput = document.querySelector('#rstudio_label_memory') as HTMLInputElement;
  const cpuInput = document.querySelector('#rstudio_label_cpus') as HTMLInputElement;

  // switch to a non-custom profile, which should disable resource inputs
  userEvent.selectOptions(profileSelect, 'default');
  expect(memoryInput.value).toBe('4');
  expect(cpuInput.value).toBe('1');
  expect(memoryInput.disabled).toBe(true);
  expect(cpuInput.disabled).toBe(true);

  // switch to the custom profile, which should enable resource inputs
  userEvent.selectOptions(profileSelect, 'custom');
  expect(profileSelect.options[3].value).toBe('custom');
  expect(memoryInput.disabled).toBe(false);
  expect(cpuInput.disabled).toBe(false);

  // modify a resource input
  userEvent.clear(memoryInput);
  userEvent.type(memoryInput, '8');
  expect(memoryInput.value).toBe('8');

  // switch out of the custom profile, which should revert the modification
  userEvent.selectOptions(profileSelect, 'default');
  expect(memoryInput.value).toBe('4');

});

test('launcher uses defaultQueue from cluster when resource profile does not specify default queue', async () => {
  const info = await loadLauncherGetInfo('resource_profiles_with_queues.json');

  // place a default queue at the cluster level and remove
  // the queue specification from the resource profile
  info.clusters[0].defaultQueue = 'normal';
  delete info.clusters[0].resourceProfiles![0].queue;
  expect(info.clusters[0].resourceProfiles![0]).not.toHaveProperty('queue');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  expect(launcherClient.spec.resource_profile).toBe('default');
  expect(launcherClient.spec.queues).toEqual([ 'normal' ]);

  const queueSelect = document.querySelector('#rstudio_label_queue') as HTMLSelectElement;
  expect(queueSelect.value).toBe('normal');
  expect(queueSelect).toHaveTextContent('(default)');

});

test('using resource profiles with queues changes the behaviour of queue inputs', async () => {
  const info = await loadLauncherGetInfo('resource_profiles_with_queues.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    // we must set an active workbench here in order to display options
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const profileSelect = document.querySelector('#rstudio_label_resource_profile') as HTMLSelectElement;

  // switch to a non-custom profile, which should disable queue selection
  userEvent.selectOptions(profileSelect, 'default');
  let queueSelect = document.querySelector('#rstudio_label_queue') as HTMLSelectElement;
  expect(queueSelect.disabled).toBe(true);
  expect(queueSelect.value).toBe('interactive');

  // switch to another non-custom profile
  userEvent.selectOptions(profileSelect, 'large');
  expect(queueSelect.disabled).toBe(true);
  expect(queueSelect.value).toBe('batch');

  // switch to the custom profile, which should enable queue selection
  userEvent.selectOptions(profileSelect, 'custom');
  // changing the profile triggers a re-render of the queue select, so query for it again
  // since react has replaced it with a new element
  queueSelect = document.querySelector('#rstudio_label_queue') as HTMLSelectElement;
  expect(profileSelect.options[4].value).toBe('custom');
  expect(queueSelect.disabled).toBe(false);

  // modify the queue
  userEvent.selectOptions(queueSelect, 'normal');
  queueSelect = document.querySelector('#rstudio_label_queue') as HTMLSelectElement;
  expect(queueSelect.value).toBe('normal');

  // switch out of the custom profile, which should revert the modification
  userEvent.selectOptions(profileSelect, 'default');
  queueSelect = document.querySelector('#rstudio_label_queue') as HTMLSelectElement;
  expect(queueSelect.disabled).toBe(true);
  expect(queueSelect.value).toBe('interactive');

  // ensure that an empty queue in the profile is treated the same as a missing queue
  userEvent.selectOptions(profileSelect, 'empty-queue');
  queueSelect = document.querySelector('#rstudio_label_queue') as HTMLSelectElement;
  expect(queueSelect.disabled).toBe(false);
  expect(launcherClient.spec.queues).toEqual([ 'interactive' ]);
});


test('using resource profiles with placement constraints changes the behaviour of placement constraint inputs', async () => {
  const info = await loadLauncherGetInfo('resource_profiles_with_constraints.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    // we must set an active workbench here in order to display options
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const profileSelect = document.querySelector('#rstudio_label_resource_profile') as HTMLSelectElement;
  let archSelect = document.querySelector('#rstudio_label_architecture') as HTMLSelectElement;
  let gresInput = document.querySelector('#rstudio_label_gres') as HTMLInputElement;

  // switch to a non-custom profile with an architecture constraint but no
  // GRES constraint
  userEvent.selectOptions(profileSelect, 'arm-profile');
  expect(archSelect.disabled).toBe(true);
  expect(gresInput.disabled).toBe(false);
  expect(archSelect.value).toBe('ARM');

  // switch to another non-custom profile with a GRES constraint but no
  // architecture constraint
  userEvent.selectOptions(profileSelect, 'gres-profile');
  archSelect = document.querySelector('#rstudio_label_architecture') as HTMLSelectElement;
  gresInput = document.querySelector('#rstudio_label_gres') as HTMLInputElement;
  expect(archSelect.disabled).toBe(false);
  expect(gresInput.disabled).toBe(true);
  expect(gresInput.value).toBe('gpu:tesla:2,gpu:kepler:2,mps:400,bandwidth:lustre:no_consume:4G');

  // switch to the custom profile, which should enable all fields
  userEvent.selectOptions(profileSelect, 'custom');
  archSelect = document.querySelector('#rstudio_label_architecture') as HTMLSelectElement;
  gresInput = document.querySelector('#rstudio_label_gres') as HTMLInputElement;
  expect(profileSelect.options[2].value).toBe('custom');
  expect(archSelect.disabled).toBe(false);
  expect(gresInput.disabled).toBe(false);

  // modify the architecture
  userEvent.selectOptions(archSelect, 'x86');
  expect(archSelect.value).toBe('x86');

  // switch out of the custom profile, which should revert the modification
  userEvent.selectOptions(profileSelect, 'arm-profile');
  archSelect = document.querySelector('#rstudio_label_architecture') as HTMLSelectElement;
  gresInput = document.querySelector('#rstudio_label_gres') as HTMLInputElement;
  expect(archSelect.disabled).toBe(true);
  expect(archSelect.value).toBe('ARM');

});

/*
const awsRoles = () => ([ 'aws:role', 'aws:role2' ]);

test('AWS roles are hidden when non RStudio Pro editor is selected', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  launcherClient.aws.credentials = awsRoles();

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);

  if (!output) { throw Error('output failed to render'); }

  let awsRole = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
  expect(awsRole).not.toBeNull();

  // select one of the unsupported workbenches, we'll just use JupyterLab as an example
  const workbenchButton = document.querySelector(`div[data-active-workbench] > button[title*="${JupyterLab}"]`) as HTMLDivElement;
  act(() => userEvent.click(workbenchButton));

  awsRole = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
  expect(awsRole).toBeNull();

});

test('AWS roles are available when resuming', async () => {
  const sessionSpec: LaunchSpec = {
    cluster: 'Kubernetes',
    container_image: 'rstudio-image',
    default_image: 'rstudio-image',
    container_images: [ 'rstudio-image' ],
    placement_constraints: [],
    queues: [],
    name: 'session',
    resource_limits: [],
    aws_role: 'aws:role'
  };

  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  launcherClient.aws.credentials = awsRoles();

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio,
    session: { id: '', url: '', launch_parameters: sessionSpec }
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const awsSelect = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
  expect(awsSelect.value).toBe('aws:role');

});

test('AWS roles are available when resuming, but default to None for sessions without one', async () => {
  const sessionSpec: LaunchSpec = {
    cluster: 'Kubernetes',
    container_image: 'rstudio-image',
    default_image: 'rstudio-image',
    container_images: [ 'rstudio-image' ],
    placement_constraints: [],
    queues: [],
    name: 'session',
    resource_limits: [],
    // No AWS role.
    aws_role: undefined
  };

  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  launcherClient.aws.credentials = awsRoles();

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio,
    session: { id: '', url: '', launch_parameters: sessionSpec }
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const awsSelect = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
  expect(awsSelect.value).toBe('');
  expect(awsSelect).toHaveTextContent('None');
});

test('the default AWS role is selected', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  launcherClient.aws.credentials = [ 'aws:role2' ];

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const awsSelect = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
  expect(awsSelect.value).toBe('aws:role2');
});

test('the None aws role is selected if default is empty', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  launcherClient.aws.credentials = awsRoles();
  launcherClient.aws.defaultCredential = '';

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const awsSelect = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
  expect(awsSelect.value).toBe('');
  expect(awsSelect).toHaveTextContent('None');

});

test('the Databricks widget is hidden when no instances are available', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  expect(document.querySelector('#rstudio_label_databricks_workspace')).toBeNull();

});

class FailingOAuthClient {
  async startAuthCodeFlow() : Promise<string> {
    const result = new Deferred<string, Error>();
    setTimeout(() => {
      result.reject(new Error('Sign-in is not supported'));
    });
    return result;
  }
}

class SucceedingOAuthClient {
  async startAuthCodeFlow() : Promise<string> {
    const result = new Deferred<string, Error>();
    setTimeout(() => {
      result.resolve('scope');
    });
    return result;
  }
}

const databricksInstances = () => ([
  {
    name: 'adb',
    display_name: 'ADB Example',
    url: 'https://adb-example.azuredatabricks.net',
    authenticated: true
  },
  {
    name: 'example',
    url: 'https://example.cloud.databricks.com',
    authenticated: false,
    oauth_client: new FailingOAuthClient()
  },
  {
    name: 'example-2',
    url: 'https://example2.cloud.databricks.com',
    authenticated: false,
    oauth_client: new SucceedingOAuthClient()
  }
]);

test('the Databricks drop-down widget works as expected', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  launcherClient.databricks.credentials = databricksInstances();

  const output = await testModal({
    remote,
    launcherClient,
    workbench: undefined
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const jupyterNotebookButton = document.querySelector('button[title*="Jupyter Notebook"]') as HTMLButtonElement;
  const jupyterLabButton = document.querySelector('button[title*="JupyterLab"]') as HTMLButtonElement;
  const vsCodeButton = document.querySelector('button[title*="VS Code"]') as HTMLButtonElement;
  const rStudioProButton = document.querySelector('button[title*="RStudio Pro"]') as HTMLButtonElement;

  // test visibility of control based on workbench selection;
  act(() => userEvent.click(jupyterNotebookButton));
  expect(document.querySelector('#rstudio_label_databricks_workspace')).toBeNull();
  act(() => userEvent.click(jupyterLabButton));
  expect(document.querySelector('#rstudio_label_databricks_workspace')).toBeNull();
  act(() => userEvent.click(vsCodeButton));
  expect(document.querySelector('#rstudio_label_databricks_workspace')).not.toBeNull();
  act(() => userEvent.click(rStudioProButton));
  expect(document.querySelector('#rstudio_label_databricks_workspace')).not.toBeNull();

  const databricksSelect = document.querySelector('#rstudio_label_databricks_workspace') as HTMLSelectElement;
  const modalOkButton = document.querySelector<HTMLButtonElement>('#modalOkBtn');
  const signInButton = () => document.querySelector('#rstudio_label_databricks_workspace + button') as HTMLButtonElement;
  const errorMessage = () => document.querySelector<HTMLDivElement>('div.decoration.error');

  // For an authenticated instance, the "sign in" button is hidden and the
  // "signed in" element is shown instead.
  let databricksSelectedOption = databricksSelect.options[databricksSelect.selectedIndex];
  expect(databricksSelectedOption.textContent).toBe('ADB Example (https://adb-example.azuredatabricks.net)');
  expect(databricksSelect.value).toBe('https://adb-example.azuredatabricks.net');
  expect(signInButton()).toHaveTextContent('Signed In');
  expect(errorMessage()).toBeNull();

  expect(modalOkButton).not.toHaveAttribute('disabled');

  // For an unauthenticated instance, the reverse is true.
  userEvent.selectOptions(databricksSelect, 'https://example.cloud.databricks.com');
  databricksSelectedOption = databricksSelect.options[databricksSelect.selectedIndex];
  expect(databricksSelectedOption.textContent).toBe('Example (https://example.cloud.databricks.com)');
  expect(signInButton()).toHaveTextContent('Sign In');

  expect(modalOkButton).toHaveAttribute('disabled');

  // Failing to sign in should change the button's text.
  const error = launcherClient.databricks.waitFor('error');

  userEvent.click(signInButton());
  expect(signInButton()).toHaveTextContent('Signing in...');

  await act(async () => {
    await error;
  });

  expect(signInButton()).toHaveTextContent('Retry');

  expect(errorMessage()).not.toBeNull();
  expect(errorMessage()).toHaveTextContent('Sign-in is not supported');

  expect(modalOkButton).toHaveAttribute('disabled');

  // Signing in successfully should hide the sign-in button.
  const signedIn = launcherClient.databricks.waitFor('end-sign-in');

  userEvent.selectOptions(databricksSelect, 'https://example2.cloud.databricks.com');
  userEvent.click(signInButton());
  expect(signInButton()).toHaveTextContent('Signing in...');

  await act(async () => {
    await signedIn;
  });

  expect(signInButton()).toHaveTextContent('Signed In');

  expect(errorMessage()).toBeNull();
  expect(modalOkButton).not.toHaveAttribute('disabled');

});

test('the Databricks drop-down widget selects the default instance', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  launcherClient.databricks.credentials = databricksInstances();
  launcherClient.databricks.defaultCredential = 'https://example2.cloud.databricks.com';

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const databricksSelect = document.querySelector('#rstudio_label_databricks_workspace') as HTMLSelectElement;
  
  // The default instance should be selected.
  const databricksSelectedOption = databricksSelect.options[databricksSelect.selectedIndex];
  expect(databricksSelectedOption.value).toBe('https://example2.cloud.databricks.com');

});

test('the Databricks drop-down selects None if the default is empty', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  launcherClient.databricks.credentials = databricksInstances();
  launcherClient.databricks.defaultCredential = '';

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const databricksSelect = document.querySelector('#rstudio_label_databricks_workspace') as HTMLSelectElement;
  
  // The 'None' option should be selected.
  const databricksSelectedOption = databricksSelect.options[databricksSelect.selectedIndex];
  expect(databricksSelectedOption.value).toBe('');
  expect(databricksSelectedOption).toHaveTextContent('None');

});
*/

test('launcher displays options for third-party Launcher plugin correctly', async () => {
  const info = await loadLauncherGetInfo('lsf.json');
  const remote = new OfflineModel('', modelData[2]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    // we must set an active workbench here in order to display options
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  // All editors should be available.
  const workbenchSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;
  expect(workbenchSelector.children.length).toBe(4);

  // Only the LSF cluster is available, so the cluster element is hidden.
  expect(document.querySelector('#rstudio_label_cluster') as HTMLSelectElement).toBeNull();

  const profileSelect = document.querySelector('#rstudio_label_resource_profile') as HTMLSelectElement;
  const memoryInput = document.querySelector('#rstudio_label_memory') as HTMLInputElement;
  const cpuInput = document.querySelector('#rstudio_label_cpus') as HTMLInputElement;

  // CPU and memory limits should be set via the resource profile.
  expect(profileSelect.value).toBe('02-small');
  expect(memoryInput.value).toBe('4');
  expect(cpuInput.value).toBe('2');

  const imageSelect = document.querySelector('#rstudio_label_image') as HTMLSelectElement;
  expect(imageSelect.value).toBe('rstudio-workbench-2024.04.0-daily-397.pro1.sif');

  // The interactive queue is the default.
  const queueSelect = document.querySelector('#rstudio_label_queue') as HTMLSelectElement;
  expect(queueSelect.disabled).toBe(false);
  expect(queueSelect.value).toBe('interactive');
});

test('launcher uses default_cluster from workbench if defined', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');
  // change the default cluster here
  info.workbenches[JupyterLab].default_cluster = 'Local';
  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  let clusterSelect = document.querySelector('#rstudio_label_cluster') as HTMLSelectElement;
  expect(clusterSelect.value).toBe('Kubernetes');

  await act(async () => {
    const setWorkbench = launcherClient.waitFor('set-workbench'); 
    launcherClient.setWorkbench(JupyterLab);

    await setWorkbench;
  });

  clusterSelect = document.querySelector('#rstudio_label_cluster') as HTMLSelectElement;
  expect(clusterSelect.value).toBe('Local');

  await act(async () => {
    const setWorkbench = launcherClient.waitFor('set-workbench'); 
    launcherClient.setWorkbench(JupyterNotebook);

    await setWorkbench;
  });

  clusterSelect = document.querySelector('#rstudio_label_cluster') as HTMLSelectElement;
  expect(clusterSelect.value).toBe('Kubernetes');
});

test('launcher will not allow non-existent cluster from config', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  // remove Kubernetes from the clusters
  // the workbenches all use 'Kubernetes' as the default cluster
  const indexOf = info.clusters.findIndex(cluster => cluster.name === 'Kubernetes');
  if (indexOf !== -1) { info.clusters.splice(indexOf, 1); }

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });
  launcherClient.setCluster = jest.fn(launcherClient.setCluster);

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  expect(launcherClient.setCluster).toHaveBeenCalledWith('Local');
  expect(launcherClient.setCluster).toHaveBeenCalledWith('Kubernetes');
  expect(launcherClient.canStartSession()).toBe(true);
  expect(launcherClient.spec.cluster).toBe('Local');
});

test('Credentials section is hidden when providers have no credentials', async () => {
  const info = await loadLauncherGetInfo('multi_workbench.json');

  const remote = new OfflineModel('', modelData[0]);
  const launcherClient = new LauncherClient({ homepageClient: remote });
  launcherClient.setCluster = jest.fn(launcherClient.setCluster);
  launcherClient.aws.fetchedCredentials = true;
  launcherClient.databricks.fetchedCredentials = true;
  launcherClient.snowflake.fetchedCredentials = true;

  const output = await testModal({
    remote,
    launcherClient,
    workbench: RStudio
  }, info);
  if (!output) { throw Error('output failed to render'); }

  const credentialsSection = document.querySelector('#rstudio_label_session_credentials');
  expect(credentialsSection).toBeNull();
});
