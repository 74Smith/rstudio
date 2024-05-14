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
import { promises as fsp } from 'fs';
import path from 'path';
import DisplayModel from '../client/DisplayModel';
import HomepageClient, { OfflineModel } from '../client/HomepageClient';
import { IModel, ISession } from '../client/Interface';
import loadTestModels from '../client/TestModelLoader';
import React from 'react';
import { within, waitFor } from '@testing-library/dom';
import { act, render } from '@testing-library/react';
import LaunchModal, { ILaunchModalProps } from './LaunchModal';
import userEvent from '@testing-library/user-event';
import { JupyterLab, JupyterNotebook, RStudio, VSCode, Workbenches } from '../client/Workbenches';

const modelData: IModel[] = [];

let scriptCode = '';

const PORT = 65100;
const URL_PREFIX = `http://localhost:${PORT}`;
const WORKBENCHES = Workbenches.slice();

const DEFAULT_NAMES = WORKBENCHES.map(workbench => `${workbench} Session`);

URL_PREFIX;

function loadLauncherGetInfo(fileName: string): () => Promise<string> {
  return async () => {
    const resolvedPath = path.resolve('./test_resources/get_info/', fileName);
    return await fsp.readFile(resolvedPath, 'utf8');
  };
}

type RenderModalParams = {
  action: (ref: React.RefObject<LaunchModal>) => void
  remote: HomepageClient
} & Partial<ILaunchModalProps>

async function testModal(defaultParams: Partial<RenderModalParams>, resuming: ISession | null = null) {
  const params: RenderModalParams = {
    remote: new OfflineModel('', modelData[0]),
    action: ref => {
      if (resuming !== null) {
        ref.current?.resumeSession(resuming);
        return;
      }
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    },
    ...defaultParams
  };

  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        { ...params }
      />);

    act(() => {
      params.action(ref);
    });
  };
  params.remote.beginPoll(callback);
}

beforeAll(async () => {
  Array.prototype.push.apply(modelData, await loadTestModels([ 
    './test_resources/model/launcher_kubernetes.json',
    './test_resources/model/no_workbenches.json'
  ]));

  // load in the launcher UI
  scriptCode = await fsp.readFile('../../../server/launcher/www-launcher/js/launcher.js', 'utf8');

  const script = document.createElement('script');
  script.innerHTML = scriptCode;
  script.type = 'text/javascript';

  document.head.appendChild(script);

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

beforeEach(() => {
  window.localStorage.clear();
});

test('test that launcherUi correctly selects image if default_image and last_used are the same', done => {
  
  const defaultImage = 'test-image1';
  const modifiedModel = JSON.parse(JSON.stringify(modelData[0])) as IModel;
  modifiedModel.sessions[0].launch_parameters.container_image = defaultImage;
  modifiedModel.sessions[0].launch_parameters.default_image = defaultImage;
  const remote = new OfflineModel('', modifiedModel);
  remote.getLastUsedImages = () => {
    return {
      'Kubernetes': defaultImage
    };
  };

  testModal({
    remote,
    rpcUrlPrefix: async () => {
      const launchParams = JSON.parse(await loadLauncherGetInfo('r_and_vs_kubernetes.json')()) as InfoResult;
      launchParams.clusters[0].defaultImage = defaultImage;
      return JSON.stringify(launchParams);
    },
    onLauncherUiRendered: async () => { 
      // need to click on one of the workbench buttons to continue with the rest of the UI
      act(() => {
        document.querySelector<HTMLButtonElement>('button[title="New RStudio Pro session"]')?.click();
      });

      const imageField = document.querySelector('#rstudio_label_image') as HTMLSelectElement;
      if (!imageField) {
        done('no image field found');
        return;
      }

      try {
        // there is no (current) when creating a new session
        // the image field should select this image and append (default) to it
        expect(imageField.value).toBe(defaultImage);
        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that launcherUi uses container_image instead of default_image, container_image at index 0', done => {
  testModal({
    remote: new OfflineModel('', modelData[0]),
    action: ref => {
      ref.current?.resumeSession(modelData[0].sessions[0]);
    },
    rpcUrlPrefix: loadLauncherGetInfo('r_and_vs_kubernetes.json'),
    onLauncherUiRendered: () => { 
      const imageField = document.querySelector('#rstudio_label_image') as HTMLSelectElement;
      if (!imageField) {
        done('no image field found');
        return;
      }

      try {
        // there should always be an option that displays the container_image from the 
        // launch parameters for a resuming session
        expect(document.querySelector('#rstudio_label_image > option[value="test-image3"]')).not.toBe(null);

        // the first item in the list should be the same as the container_image
        expect((imageField.children[0] as HTMLOptionElement).value).toBe('test-image3');

        // a (current) hint should be appended to the display of this option
        expect((imageField.children[0] as HTMLOptionElement).textContent).toBe('test-image3 (current)');
        expect(imageField.value).toBe('test-image3');
        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

  
test('test that launcherUi uses default_image when unknown images are not allowed', done => {
  testModal({
    remote: new OfflineModel('', modelData[0]),
    action: ref => {
      ref.current?.resumeSession(modelData[0].sessions[0]);
    },
    rpcUrlPrefix: loadLauncherGetInfo('no_unknown_images.json'),
    onLauncherUiRendered: info => { 
      const imageField = document.querySelector('#rstudio_label_image') as HTMLSelectElement;
      if (!imageField) {
        done('no image field found');
        return;
      }

      try {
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
        done();
      } catch (err) {
        done(err);
      }
    }
  });

});

test('test that launcherUi can handle zero available images for a cluster', done => {
  testModal({
    remote: new OfflineModel('', modelData[0]),
    action: ref => {
      ref.current?.resumeSession(modelData[0].sessions[0]);
    },
    rpcUrlPrefix: loadLauncherGetInfo('no_session_images.json'),
    onLauncherUiRendered: info => { 
      const imageField = document.querySelector('#rstudio_label_image') as HTMLParagraphElement;
      if (!imageField) {
        done('no image field found');
        return;
      }

      try {
        // according to this particular model, there are no availableImages to select
        // The UI will should present a fixed value with the default image of the default workbench (Which is RStudio)
        expect(imageField.textContent).toBe(info.workbenches[RStudio].default_image);

        done();
      } catch (err) {
        done(err);
      }

    }
  });
});

function checkStartButtonDisabled(document: Document): boolean {
  const startButtonEl = document.querySelector('#modalOkBtn');
  const autoJoinButtonEl = document.querySelector('#modal-auto-join-button');
  if (!startButtonEl || !autoJoinButtonEl) { return false; }


  return Array.from(startButtonEl.classList).includes('disabled') && 
    Array.from(autoJoinButtonEl.classList).includes('disabled');
}

test('no launcher options appear when no workbench is selected', done => {
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => { 
      const launcherUi = document.querySelector('.launcher-ui') as HTMLDivElement;
      try {
        // launcherUi is the container for the launcher UI loaded from the
        // launcher script. This should have nothing in it when there is
        // no active workbench selected.
        expect(launcherUi?.children?.length).toBe(0);

        expect(checkStartButtonDisabled(document)).toBe(true);

        done();
      } catch (err) {
        done(err);
      }

    }
  });
});

test('test that launcher switches images after user has manually changed name', done => {
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => { 
      try {

        const imageSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;             

        // must set an active editor here in order to display the workbench options
        act(() => {
          userEvent.click(imageSelector.children[0] as HTMLDivElement);
        });

        const workbenchField = document.querySelector('#rstudio_label_editor') as HTMLSelectElement;
        const nameField = document.querySelector('#rstudio_label_session_name') as HTMLInputElement;

        // manually change the name field value so that it will no longer update
        // when the user switches through the available workbenches
        nameField.value = 'Custom Name';
        nameField.dispatchEvent(new Event('change'));

        for(let c = 0; c < imageSelector.children.length; c++) {
          const workbenchButton = imageSelector.children[c] as HTMLDivElement;
          act(() => {
            userEvent.click(workbenchButton);
          });
          const imageField = document.querySelector('#rstudio_label_image') as HTMLSelectElement;

          // user manually changed name, so it should never change
          expect(nameField.value).toBe('Custom Name');

          switch(workbenchField.value) {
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

        done();

      } catch (err) {
        done(err);
      }

    }
  });
});

test('test that launcher switches images and auto-generates names', done => {
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => { 
      try {
        const imageSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;             

        // must set an active editor here in order to display the workbench options
        act(() => {
          userEvent.click(imageSelector.children[0] as HTMLDivElement);
        });

        const workbenchField = document.querySelector('#rstudio_label_editor') as HTMLSelectElement;
        const nameField = document.querySelector('#rstudio_label_session_name') as HTMLInputElement;

        for(let c = 0; c < imageSelector.children.length; c++) {
          const workbenchButton = imageSelector.children[c] as HTMLDivElement;
          act(() => {
            userEvent.click(workbenchButton);
          });
          const imageField = document.querySelector('#rstudio_label_image') as HTMLSelectElement;

          expect(nameField.value).toBe(`${workbenchField.value} Session`);

          switch(workbenchField.value) {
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

        done();

      } catch (err) {
        done(err);
      }
 
    }
  });
});

test('test that launcher displays a message when all workbenches are disabled', done => {
  // Take the model without workbenches
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('no_workbenches.json'),
    onLauncherUiRendered: () => { 
      try {
        const expectedMessage = 'All types of sessions are disabled in the Posit Workbench configuration. Please contact your system administrator for assistance.';
        const workbenchSelector = document.querySelector('div.workbench-selection') as HTMLDivElement; 

        expect(workbenchSelector.textContent).toBe(expectedMessage);

        expect(checkStartButtonDisabled(document)).toBe(true);

        done();
      } catch (err) {
        done(err);
      }
    }
  });

});

test('test that launcher displays a message when JupyterLab session components are missing', done => {
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('missing_components.json'),
    onLauncherUiRendered: () => {
      try {
        const jupyterLabBtn = document.querySelector('div[data-active-workbench] > [title="New JupyterLab session"]') as HTMLDivElement;             

        // must set an active editor here in order to display the workbench options
        act(() => {
          userEvent.click(jupyterLabBtn);
        });

        const fieldSetEl = document.querySelector('fieldset') as HTMLElement;
        expect(fieldSetEl.textContent?.includes('JupyterLab Sessions cannot be started because a necessary dependency is not installed: Jupyter.')).toBe(true);
        expect(fieldSetEl.textContent?.includes('Please contact your system administrator for assistance.')).toBe(true);
        expect(fieldSetEl.textContent?.includes('More details about installing Jupyter can be found here.')).toBe(true);

        const hrefEl = fieldSetEl.querySelector('a') as HTMLAnchorElement;
        expect(hrefEl).toHaveAttribute('href', 'https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html');

        expect(checkStartButtonDisabled(document)).toBe(true);

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that launcher displays a message when Jupyter Notebook session components are missing', done => {
  // Take the model without workbenches
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('missing_components.json'),
    onLauncherUiRendered: () => {
      try {
        const jupyterNbBtn = document.querySelector('div[data-active-workbench] > [title="New Jupyter Notebook session"]') as HTMLDivElement;             

        // must set an active editor here in order to display the workbench options
        act(() => {
          userEvent.click(jupyterNbBtn);
        });

        const fieldSetEl = document.querySelector('fieldset') as HTMLElement;
        expect(fieldSetEl.textContent?.includes('Jupyter Notebook Sessions cannot be started because a necessary dependency is not installed: Jupyter.')).toBe(true);
        expect(fieldSetEl.textContent?.includes('Please contact your system administrator for assistance.')).toBe(true);
        expect(fieldSetEl.textContent?.includes('More details about installing Jupyter can be found here.')).toBe(true);

        const hrefEl = fieldSetEl.querySelector('a') as HTMLAnchorElement;
        expect(hrefEl).toHaveAttribute('href', 'https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html');

        expect(checkStartButtonDisabled(document)).toBe(true);

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that launcher displays a message when RStudio Pro session components are missing', done => {
  // Take the model without workbenches
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('missing_components.json'),
    onLauncherUiRendered: () => {
      try {
        const rstudioProBtn = document.querySelector('div[data-active-workbench] > [title="New RStudio Pro session"]') as HTMLDivElement;             

        // must set an active editor here in order to display the workbench options
        act(() => {
          userEvent.click(rstudioProBtn);
        });

        const fieldSetEl = document.querySelector('fieldset') as HTMLElement;
        expect(fieldSetEl.textContent?.includes('RStudio Pro Sessions cannot be started because a necessary dependency is not installed: R.')).toBe(true);
        expect(fieldSetEl.textContent?.includes('Please contact your system administrator for assistance.')).toBe(true);
        expect(fieldSetEl.textContent?.includes('More details about installing R can be found here.')).toBe(true);

        const hrefEl = fieldSetEl.querySelector('a') as HTMLAnchorElement;
        expect(hrefEl).toHaveAttribute('href', 'https://docs.posit.co/resources/install-r/');

        expect(checkStartButtonDisabled(document)).toBe(true);

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that launcher displays a message when VS Code session components are missing', done => {
  // Take the model without workbenches
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('missing_components.json'),
    onLauncherUiRendered: () => {
      try {
        const vsCodeBtn = document.querySelector('div[data-active-workbench] > [title="New VS Code session"]') as HTMLDivElement;             

        // must set an active editor here in order to display the workbench options
        act(() => {
          userEvent.click(vsCodeBtn);
        });

        const fieldSetEl = document.querySelector('fieldset') as HTMLElement;
        expect(fieldSetEl.textContent?.includes('VS Code Sessions cannot be started because a necessary dependency is not installed: code-server.')).toBe(true);
        expect(fieldSetEl.textContent?.includes('Please contact your system administrator for assistance.')).toBe(true);
        expect(fieldSetEl.textContent?.includes('More details about installing code-server can be found here.')).toBe(true);

        const hrefEl = fieldSetEl.querySelector('a') as HTMLAnchorElement;
        expect(hrefEl).toHaveAttribute('href', 'https://docs.posit.co/ide/server-pro/vscode_sessions/installation.html');

        expect(checkStartButtonDisabled(document)).toBe(true);

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that the Cluster widget is visible only when multiple Launcher clusters are available', done => {
  // Take the model without workbenches
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => {
      try {
        const editorSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;

        // Multiple clusters are available for RStudio Pro, so the cluster
        // dialog should be visible.
        act(() => userEvent.click(editorSelector.children[0] as HTMLDivElement));
        const clusterContainer = document.querySelector('#rstudio_group_cluster') as HTMLSelectElement;
        expect(clusterContainer.style.display).toBe('');

        // But only one cluster is available for VS Code, so the cluster dialog
        // should be hidden.
        act(() => userEvent.click(editorSelector.children[3] as HTMLDivElement));
        expect(clusterContainer.style.display).toBe('none');

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that using resource profiles changes the behaviour of resource inputs', done => {
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('resource_profiles.json'),
    onLauncherUiRendered: () => {
      try {
        // we must set an active editor here in order to display the workbench options
        const editorSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;
        act(() => userEvent.click(editorSelector.children[0] as HTMLDivElement));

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
        userEvent.type(memoryInput, '8192');
        expect(memoryInput.value).toBe('8192');

        // switch out of the custom profile, which should revert the modification
        userEvent.selectOptions(profileSelect, 'default');
        expect(memoryInput.value).toBe('4');

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that using resource profiles with queues changes the behaviour of queue inputs', done => {
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('resource_profiles_with_queues.json'),
    onLauncherUiRendered: () => {
      try {
        // we must set an active editor here in order to display the workbench options
        const editorSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;
        act(() => userEvent.click(editorSelector.children[0] as HTMLDivElement));

        const profileSelect = document.querySelector('#rstudio_label_resource_profile') as HTMLSelectElement;
        const queueSelect = document.querySelector('#rstudio_label_queue') as HTMLSelectElement;

        // switch to a non-custom profile, which should disable queue selection
        userEvent.selectOptions(profileSelect, 'default');
        expect(queueSelect.disabled).toBe(true);
        expect(queueSelect.value).toBe('interactive');

        // switch to another non-custom profile
        userEvent.selectOptions(profileSelect, 'large');
        expect(queueSelect.disabled).toBe(true);
        expect(queueSelect.value).toBe('batch');

        // switch to the custom profile, which should enable queue selection
        userEvent.selectOptions(profileSelect, 'custom');
        expect(profileSelect.options[3].value).toBe('custom');
        expect(queueSelect.disabled).toBe(false);

        // modify the queue
        userEvent.selectOptions(queueSelect, 'normal');
        expect(queueSelect.value).toBe('normal');

        // switch out of the custom profile, which should revert the modification
        userEvent.selectOptions(profileSelect, 'default');
        expect(queueSelect.disabled).toBe(true);
        expect(queueSelect.value).toBe('interactive');

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that using resource profiles with placement constraints changes the behaviour of placement constraint inputs', done => {
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('resource_profiles_with_constraints.json'),
    onLauncherUiRendered: () => {
      try {
        // we must set an active editor here in order to display the workbench options
        const editorSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;
        act(() => userEvent.click(editorSelector.children[0] as HTMLDivElement));

        const profileSelect = document.querySelector('#rstudio_label_resource_profile') as HTMLSelectElement;
        const archSelect = document.querySelector('#rstudio_label_architecture') as HTMLSelectElement;
        const gresInput = document.querySelector('#rstudio_label_gres') as HTMLInputElement;

        // switch to a non-custom profile with an architecture constraint but no
        // GRES constraint
        userEvent.selectOptions(profileSelect, 'arm-profile');
        expect(archSelect.disabled).toBe(true);
        expect(gresInput.disabled).toBe(false);
        expect(archSelect.value).toBe('ARM');

        // switch to another non-custom profile with a GRES constraint but no
        // architecture constraint
        userEvent.selectOptions(profileSelect, 'gres-profile');
        expect(archSelect.disabled).toBe(false);
        expect(gresInput.disabled).toBe(true);
        expect(gresInput.value).toBe('gpu:tesla:2,gpu:kepler:2,mps:400,bandwidth:lustre:no_consume:4G');

        // switch to the custom profile, which should enable all fields
        userEvent.selectOptions(profileSelect, 'custom');
        expect(profileSelect.options[2].value).toBe('custom');
        expect(archSelect.disabled).toBe(false);
        expect(gresInput.disabled).toBe(false);

        // modify the architecture
        userEvent.selectOptions(archSelect, 'x86');
        expect(archSelect.value).toBe('x86');

        // switch out of the custom profile, which should revert the modification
        userEvent.selectOptions(profileSelect, 'arm-profile');
        expect(archSelect.disabled).toBe(true);
        expect(archSelect.value).toBe('ARM');

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

// create a test client class that returns something for "fetchAwsRoles" when invoked
class AwsHomepageClient extends OfflineModel {
  public async fetchAwsRoles(): Promise<string[]> {
    return [ 'aws:role', 'aws:role2' ];
  }
}

test('test that aws profiles are hidden when non RStudio Pro editor is selected', done => {
  
  const awsHomepageClient = new AwsHomepageClient('', modelData[0]);

  testModal({
    remote: awsHomepageClient,
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => {
      try {
        // select rstudio pro and verify AWS Role is visible
        const rstudioEditorButton = document.querySelector(`div[data-active-workbench] > button[title*="${RStudio}"]`) as HTMLDivElement;
        act(() => userEvent.click(rstudioEditorButton));

        const awsRole = document.querySelector('#rstudio_group_aws_role') as HTMLSelectElement;

        expect(awsRole.style.display).not.toBe('none');
        expect(awsRole.ariaHidden).toBe('false');

        // select something else, we'll just use jupyterlab as an example
        const nonRstudioEditorButton = document.querySelector(`div[data-active-workbench] > button[title*="${JupyterLab}"]`) as HTMLDivElement;
        act(() => userEvent.click(nonRstudioEditorButton));

        expect(awsRole.style.display).toBe('none');
        expect(awsRole.ariaHidden).toBe('true');

        done();
      } catch (err) {
        done(err);
      }
    } 
  });
});

test('test that AWS roles are available when resuming', done => {
  // @ts-expect-error: TS2740
  const session: ISession = {
    // Only fill in what is actually required for rendering the modal.
    display_name: 'RStudio Pro Session',
    running: false,
    activity_state: 'suspended',
    launch_parameters: {
      cluster: 'Kubernetes',
      container_image: 'rstudio-image',
      default_image: 'rstudio-image',
      container_images: [ 'rstudio-image' ],
      placement_constraints: [],
      queues: [],
      name: 'session',
      resource_limits: [],
      aws_role: 'aws:role'
    }
  };
  testModal({
    remote: new AwsHomepageClient('', modelData[0]),
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => {
      try {
        const awsSelect = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
        expect(awsSelect.value).toBe('aws:role');
        done();
      } catch (err) {
        done(err);
      }
    }
  }, session);
});

test('test that AWS roles are available when resuming, but default to None for sessions without one', done => {
  // @ts-expect-error: TS2740
  const session: ISession = {
    // Only fill in what is actually required for rendering the modal.
    display_name: 'RStudio Pro Session',
    running: false,
    activity_state: 'suspended',
    launch_parameters: {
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
    }
  };
  testModal({
    remote: new AwsHomepageClient('', modelData[0]),
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => {
      try {
        const awsSelect = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
        expect(awsSelect.value).toBe('None');
        done();
      } catch (err) {
        done(err);
      }
    }
  }, session);
});

class AwsHomepageClientWithDefault extends AwsHomepageClient {
  public getDefaultAwsRole(): string | null {
    return 'aws:role2';
  }
}

test('that the default AWS role is selected', done => {
  testModal({
    remote: new AwsHomepageClientWithDefault('', modelData[0]),
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => {
      try {
        const rstudioEditorButton = document.querySelector(`div[data-active-workbench] > button[title*="${RStudio}"]`) as HTMLDivElement;
        act(() => userEvent.click(rstudioEditorButton));
        const awsSelect = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
        expect(awsSelect.value).toBe('aws:role2');
        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

class AwsHomepageClientWithNoneDefault extends AwsHomepageClient {
  public getDefaultAwsRole(): string | null {
    return '';
  }
}

test('that the None aws role is selected if default is empty', done => {
  testModal({
    remote: new AwsHomepageClientWithNoneDefault('', modelData[0]),
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => {
      try {
        const rstudioEditorButton = document.querySelector(`div[data-active-workbench] > button[title*="${RStudio}"]`) as HTMLDivElement;
        act(() => userEvent.click(rstudioEditorButton));
        const awsSelect = document.querySelector('#rstudio_label_aws_role') as HTMLSelectElement;
        expect(awsSelect.value).toBe('None');
        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

test('test that the Databricks widget is hidden when no instances are available', done => {
  testModal({
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: () => {
      try {
        const editorSelector = document.querySelector('div[data-active-workbench]') as HTMLDivElement;
        act(() => userEvent.click(editorSelector.children[0] as HTMLDivElement));

        expect(document.querySelector('#rstudio_group_databricks_workspace')).toBeNull();

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});


class FailingOAuthClient {
  async startAuthCodeFlow() : Promise<string> {
    throw Error('Sign-in is not supported');
  }
}

class SucceedingOAuthClient {
  async startAuthCodeFlow() : Promise<string> {
    return 'scope';
  }
}

// A mock homepage client that returns something realistic for fetchDatabricksInstances().
class DatabricksHomepageClient extends OfflineModel {
  public async fetchDatabricksInstances(): Promise<DatabricksInstance[]> {
    return [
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
    ];
  }
  public getDefaultDatabricksInstance(): string | null {
    return null;
  }
}

test('test that the Databricks dropdown widget works as expected', done => {
  testModal({
    remote: new DatabricksHomepageClient('', modelData[0]),
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: async () => {
      try {
        const jupyterNotebookButton = document.querySelector('button[title*="Jupyter Notebook"]') as HTMLButtonElement;
        const jupyterLabButton = document.querySelector('button[title*="JupyterLab"]') as HTMLButtonElement;
        const vsCodeButton = document.querySelector('button[title*="VS Code"]') as HTMLButtonElement;
        const rStudioProButton = document.querySelector('button[title*="RStudio Pro"]') as HTMLButtonElement;

        // test visibility of control based on workbench selection;
        act(() => userEvent.click(jupyterNotebookButton));
        expect(document.querySelector('#rstudio_group_databricks_workspace')).toBeNull();
        act(() => userEvent.click(jupyterLabButton));
        expect(document.querySelector('#rstudio_group_databricks_workspace')).toBeNull();
        act(() => userEvent.click(vsCodeButton));
        expect(document.querySelector('#rstudio_group_databricks_workspace')).not.toBeNull();
        act(() => userEvent.click(rStudioProButton));
        expect(document.querySelector('#rstudio_group_databricks_workspace')).not.toBeNull();

        const databricksWorkspace = document.querySelector('#rstudio_group_databricks_workspace') as HTMLDivElement;
        const databricksSelect = document.querySelector('#rstudio_label_databricks_workspace') as HTMLSelectElement;
        const signIn = within(databricksWorkspace).getByText<HTMLButtonElement>('Sign In');
        const signedIn = within(databricksWorkspace).getByText<HTMLSpanElement>('Signed In');
        const errorMessage = document.querySelector<HTMLParagraphElement>('.input-error');
        const modalOkButton = document.querySelector<HTMLButtonElement>('#modalOkBtn');

        // For an authenticated instance, the "sign in" button is hidden and the
        // "signed in" element is shown instead.
        let databricksSelectedOption = databricksSelect.options[databricksSelect.selectedIndex];
        expect(databricksSelectedOption.textContent).toBe('ADB Example (https://adb-example.azuredatabricks.net)');
        expect(databricksSelect.value).toBe('https://adb-example.azuredatabricks.net');
        expect(signIn.style.display).toBe('none');
        expect(signIn.disabled).toBe(true);
        expect(signedIn.style.display).not.toBe('none');
        expect(signedIn.ariaHidden).toBe('false');
        expect(errorMessage).not.toBeVisible();
        await waitFor(() => { modalOkButton?.getAttribute('disabled'); });
        expect(modalOkButton?.getAttribute('disabled')).toBe(null);

        // For an unauthenticated instance, the reverse is true.
        userEvent.selectOptions(databricksSelect, 'https://example.cloud.databricks.com');
        databricksSelectedOption = databricksSelect.options[databricksSelect.selectedIndex];
        expect(databricksSelectedOption.textContent).toBe('Example (https://example.cloud.databricks.com)');
        expect(signIn.style.display).not.toBe('none');
        expect(signIn.disabled).toBe(false);
        expect(signedIn.style.display).toBe('none');
        expect(signedIn.ariaHidden).toBe('true');
        await waitFor(() => { modalOkButton?.getAttribute('disabled'); });
        expect(modalOkButton?.getAttribute('disabled')).not.toBe(null);

        // Failing to sign in should change the button's text.
        userEvent.click(signIn);
        expect(within(databricksWorkspace).getByText('Signing In...')).toBeInTheDocument();

        await within(databricksWorkspace).findByText('Retry');

        expect(errorMessage).toBeVisible();
        expect(errorMessage?.textContent).toBe('Sign-in is not supported');
        await waitFor(() => { modalOkButton?.getAttribute('disabled'); });
        expect(modalOkButton?.getAttribute('disabled')).not.toBe(null);

        // Signing in successfully should hide the sign-in button.
        userEvent.selectOptions(databricksSelect, 'https://example2.cloud.databricks.com');
        userEvent.click(signIn);
        await waitFor(() => {
          expect(signIn.style.display).toBe('none');
          expect(signIn.disabled).toBe(true);
          expect(signedIn.style.display).not.toBe('none');
          expect(signedIn.ariaHidden).toBe('false');
          expect(errorMessage).not.toBeVisible();
          expect(modalOkButton?.getAttribute('disabled')).toBe(null);
        });

        done();
      } catch (err) {
        done(err);
      }
    }
  });
});

class DatabricksHomepageClientWithDefault extends DatabricksHomepageClient {
  public getDefaultDatabricksInstance(): string | null {
    return 'https://example2.cloud.databricks.com';
  }
}

test('test that the Databricks dropdown widget selects the default instance', done => {
  testModal({
    remote: new DatabricksHomepageClientWithDefault('', modelData[0]),
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: async () => {
      try {
        const rstudioEditorButton = document.querySelector(`div[data-active-workbench] > button[title*="${RStudio}"]`) as HTMLDivElement;
        act(() => userEvent.click(rstudioEditorButton));

        const databricksSelect = document.querySelector('#rstudio_label_databricks_workspace') as HTMLSelectElement;
        
        // The default instance should be selected.
        const databricksSelectedOption = databricksSelect.options[databricksSelect.selectedIndex];
        expect(databricksSelectedOption.value).toBe('https://example2.cloud.databricks.com');

        done();
      }
      catch (err) {
        done(err);
      }
    }
  });
});

class DatabricksHomepageClientWithNoneDefault extends DatabricksHomepageClient {
  public getDefaultDatabricksInstance(): string | null {
    return '';
  }
}

test('test that the Databricks dropdown widget selects None if the default is empty', done => {
  testModal({
    remote: new DatabricksHomepageClientWithNoneDefault('', modelData[0]),
    rpcUrlPrefix: loadLauncherGetInfo('multi_workbench.json'),
    onLauncherUiRendered: async () => {
      try {
        const rstudioEditorButton = document.querySelector(`div[data-active-workbench] > button[title*="${RStudio}"]`) as HTMLDivElement;
        act(() => userEvent.click(rstudioEditorButton));

        const databricksSelect = document.querySelector('#rstudio_label_databricks_workspace') as HTMLSelectElement;
        
        // The 'None' option should be selected.
        const databricksSelectedOption = databricksSelect.options[databricksSelect.selectedIndex];
        expect(databricksSelectedOption.value).toBe('None');

        done();
      }
      catch (err) {
        done(err);
      }
    }
  });
});
