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
import MockServer from './client/MockServer';
import { promises as fsp, createReadStream } from 'fs';
import path from 'path';
import DisplayModel from './client/DisplayModel';
import { OfflineModel } from './client/HomepageClient';
import { IModel } from './client/Interface';
import loadTestModels from './client/TestModelLoader';
import React from 'react';
import { act, render } from '@testing-library/react';
import LaunchModal from './LaunchModal';
import userEvent from '@testing-library/user-event';
import { JupyterLab, JupyterNotebook, RStudio, VSCode, Workbenches } from './client/Workbenches';

const modelData: IModel[] = [];

let scriptCode = '';

const PORT = 65100;
const URL_PREFIX = `http://localhost:${PORT}`;
const WORKBENCHES = Workbenches.slice();

const DEFAULT_NAMES = WORKBENCHES.map(workbench => `${workbench} Session`);

URL_PREFIX;

const mockServer = new MockServer({ port: PORT });

beforeAll(async () => {
  Array.prototype.push.apply(modelData, await loadTestModels([ 
    './test_resources/model/launcher_kubernetes.json',
    './test_resources/model/no_workbenches.json'
   ]));

  // load in the launcher UI
  scriptCode = await fsp.readFile('../../../server/launcher/www-launcher/js/launcher.js', 'utf8');

  // Use a get_info response that allows unknown images
  mockServer.addHandler('model', /.*/g, (url, req, res) => {
    return new Promise((resolve, reject) => {
      url;
      req;
      // console.log(`handling request for "${url.toString()}."`);

      const pathname = url.pathname.toLowerCase();
      let readStreamSource = path.resolve('./test_resources/get_info/r_and_vs_kubernetes.json');
      if (pathname.startsWith('/no-unknown')) {
        readStreamSource = path.resolve('./test_resources/get_info/no_unknown_images.json');
      } else if (pathname.startsWith('/info-failure')) {
        readStreamSource = path.resolve('./test_resources/get_info/no_session_images.json');
      } else if (pathname.startsWith('/info-multi-workbench')) {
        readStreamSource = path.resolve('./test_resources/get_info/multi_workbench.json');
      } else if (pathname.startsWith('/no-workbenches')) {
        readStreamSource = path.resolve('./test_resources/get_info/no_workbenches.json')
      } else if (pathname.startsWith('/missing-components')) {
        readStreamSource = path.resolve('./test_resources/get_info/missing_components.json')
      }

      const responseStream = createReadStream(readStreamSource);
      res.setHeader('Content-Type', 'application/json');
      responseStream.pipe(res);
      responseStream.on('error', reject);
      responseStream.on('end', () => {
        res.destroy();
        resolve();
      });
    });
  });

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

  await mockServer.listen();
});

afterAll(async () => {
  await mockServer.close();
});

test('test that launcherUi uses container_image instead of default_image, container_image at index 0', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;

    const ref = React.createRef<LaunchModal>();
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ info => { 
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

        } }
        rpcUrlPrefix={ URL_PREFIX }
      />);

    act(() => {
      ref.current?.resumeSession(modelData[0].sessions[0]);
    });

  };
  model.beginPoll(callback);
});

  
test('test that launcherUi uses default_image when unknown images are not allowed', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;

    const ref = React.createRef<LaunchModal>();
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ info => { 
          const imageField = document.querySelector('#rstudio_label_image') as HTMLSelectElement;
          if (!imageField) {
            done('no image field found');
            return;
          }

          try {
            // for unknown images not allowed, the "test-image3" is not included,
            // so it SHOULD be null when queried
            expect(document.querySelector('#rstudio_label_image > option[value="test-image3"]')).toBe(null);

            const defaultImageValue = info.clusters[0].defaultImage;

            // the first item in the list should be the default image for 
            // the only cluster in this get_info result
            expect((imageField.children[0] as HTMLOptionElement).value).toBe(defaultImageValue);

            // a (current) hint should be appended to the display of this option
            expect((imageField.children[0] as HTMLOptionElement).textContent).toBe(`${defaultImageValue} (default)`);
            expect(imageField.value).toBe(defaultImageValue);
            done();
          } catch (err) {
            done(err);
          }

        } }
        rpcUrlPrefix={ `${URL_PREFIX}/no-unknown` }
      />);

    act(() => {
      ref.current?.resumeSession(modelData[0].sessions[0]);
    });
  };

  model.beginPoll(callback);
});

test('test that launcherUi can handle zero available images for a cluster', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;

    const ref = React.createRef<LaunchModal>();
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ info => { 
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

        } }
        rpcUrlPrefix={ `${URL_PREFIX}/info-failure` }
      />);

    act(() => {
      ref.current?.resumeSession(modelData[0].sessions[0]);
    });

  };
  model.beginPoll(callback);
});

test('no launcher options appear when no workbench is selected', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ () => { 
          const launcherUi = document.querySelector('.launcher-ui') as HTMLDivElement;
          try {
            // launcherUi is the container for the launcher UI loaded from the
            // launcher script. This should have nothing in it when there is
            // no active workbench selected.
            expect(launcherUi?.children?.length).toBe(0);

            done();
          } catch (err) {
            done(err);
          }

        } }
        rpcUrlPrefix={ `${URL_PREFIX}/info-multi-workbench` }
      />);

    act(() => {
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    });
  };
  model.beginPoll(callback);
});

test('test that launcher switches images after user has manually changed name', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ () => { 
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

        } }
        rpcUrlPrefix={ `${URL_PREFIX}/info-multi-workbench` }
      />);

    act(() => {
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    });
  };
  model.beginPoll(callback);
});

test('test that launcher switches images and auto-generates names', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ () => { 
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

        } }
        rpcUrlPrefix={ `${URL_PREFIX}/info-multi-workbench` }
      />);

    act(() => {
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    });
  };
  model.beginPoll(callback);
});

test('test that launcher displays a message when all workebenches are disabled', done => {
  // Take the model without workbenches
  const model = new OfflineModel('', modelData[1]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ () => { 
          try {
            const expectedMessage = "No Workbenches available. Please contact your system administrator for assistance.";
            const workbenchSelector = document.querySelector('div.workbench-selection') as HTMLDivElement; 
            
            expect(workbenchSelector.children.length).toBe(1);
            expect(workbenchSelector.children[0]).toBeTruthy();
            expect(workbenchSelector.children[0].textContent).toBeTruthy();
            expect(workbenchSelector.children[0].textContent).toBe(expectedMessage);

            done();
          } catch (err) {
            done(err);
          }
        } }
        rpcUrlPrefix={ `${URL_PREFIX}/no-workbenches` }
      />);

    act(() => {
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    });
  };
  model.beginPoll(callback);
});

test('test that launcher displays a message when JupyterLab session components are missing', done => {
  // Take the model without workbenches
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ () => { 
          try {
            const jupyterLabBtn = document.querySelector('div[data-active-workbench] > [title="JupyterLab"]') as HTMLDivElement;             

            // must set an active editor here in order to display the workbench options
            act(() => {
              userEvent.click(jupyterLabBtn);
            });

            const fieldSetEle = document.querySelector('fieldset') as HTMLElement;

            expect(fieldSetEle.childElementCount).toBe(4);
            expect(fieldSetEle.children[1].textContent).toBeTruthy();
            expect(fieldSetEle.children[1].textContent?.includes("JupyterLab Sessions cannot be started because a necessary dependency is not installed: Jupyter."));
            expect(fieldSetEle.children[1].textContent?.includes("Please contact your system adminstrator for assistance."));

            expect(fieldSetEle.children[3].textContent).toBeTruthy();
            expect(fieldSetEle.children[3].textContent?.includes("More details about installing Jupyter can be found here."));
            expect(fieldSetEle.children[3].childElementCount).toBe(1);
            expect(fieldSetEle.children[3].children[0] as HTMLLinkElement).toHaveAttribute('href', 'https://docs.rstudio.com/rsw/integration/jupyter-standalone/');

            done();
          } catch (err) {
            done(err);
          }
        } }
        rpcUrlPrefix={ `${URL_PREFIX}/missing-components` }
      />);

    act(() => {
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    });
  };
  model.beginPoll(callback);
});

test('test that launcher displays a message when Jupyter Notebook session components are missing', done => {
  // Take the model without workbenches
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ () => { 
          try {
            const jupyterNbBtn = document.querySelector('div[data-active-workbench] > [title="Jupyter Notebook"]') as HTMLDivElement;             

            // must set an active editor here in order to display the workbench options
            act(() => {
              userEvent.click(jupyterNbBtn);
            });

            const fieldSetEle = document.querySelector('fieldset') as HTMLElement;

            expect(fieldSetEle.childElementCount).toBe(4);
            expect(fieldSetEle.children[1].textContent).toBeTruthy();
            expect(fieldSetEle.children[1].textContent?.includes("Jupyter Notebook Sessions cannot be started because a necessary dependency is not installed: Jupyter."));
            expect(fieldSetEle.children[1].textContent?.includes("Please contact your system adminstrator for assistance."));

            expect(fieldSetEle.children[3].textContent).toBeTruthy();
            expect(fieldSetEle.children[3].textContent?.includes("More details about installing Jupyter can be found here."));
            expect(fieldSetEle.children[3].childElementCount).toBe(1);
            expect(fieldSetEle.children[3].children[0] as HTMLLinkElement).toHaveAttribute('href', 'https://docs.rstudio.com/rsw/integration/jupyter-standalone/');

            done();
          } catch (err) {
            done(err);
          }
        } }
        rpcUrlPrefix={ `${URL_PREFIX}/missing-components` }
      />);

    act(() => {
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    });
  };
  model.beginPoll(callback);
});

test('test that launcher displays a message when RStudio Pro session components are missing', done => {
  // Take the model without workbenches
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ () => { 
          try {
            const rstudioProBtn = document.querySelector('div[data-active-workbench] > [title="RStudio Pro"]') as HTMLDivElement;             

            // must set an active editor here in order to display the workbench options
            act(() => {
              userEvent.click(rstudioProBtn);
            });

            const fieldSetEle = document.querySelector('fieldset') as HTMLElement;

            expect(fieldSetEle.childElementCount).toBe(4);
            expect(fieldSetEle.children[1].textContent).toBeTruthy();
            expect(fieldSetEle.children[1].textContent?.includes("RStudio Pro Sessions cannot be started because a necessary dependency is not installed: R."));
            expect(fieldSetEle.children[1].textContent?.includes("Please contact your system adminstrator for assistance."));

            expect(fieldSetEle.children[3].textContent).toBeTruthy();
            expect(fieldSetEle.children[3].textContent?.includes("More details about installing R can be found here."));
            expect(fieldSetEle.children[3].childElementCount).toBe(1);
            expect(fieldSetEle.children[3].children[0] as HTMLLinkElement).toHaveAttribute('href', 'https://docs.rstudio.com/resources/install-r/');

            done();
          } catch (err) {
            done(err);
          }
        } }
        rpcUrlPrefix={ `${URL_PREFIX}/missing-components` }
      />);

    act(() => {
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    });
  };
  model.beginPoll(callback);
});

test('test that launcher displays a message when VS Code session components are missing', done => {
  // Take the model without workbenches
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    const ref = React.createRef<LaunchModal>();
   
    render(
      <LaunchModal 
        remote={ model } 
        display={ displayModel } 
        hideCancel={ false } 
        forceNav={ false } 
        ref={ ref }
        onError={ () => { /* do nothing */ } }
        onLauncherUiRendered={ () => { 
          try {
            const vsCodeBtn = document.querySelector('div[data-active-workbench] > [title="VS Code"]') as HTMLDivElement;             

            // must set an active editor here in order to display the workbench options
            act(() => {
              userEvent.click(vsCodeBtn);
            });

            const fieldSetEle = document.querySelector('fieldset') as HTMLElement;

            expect(fieldSetEle.childElementCount).toBe(4);
            expect(fieldSetEle.children[1].textContent).toBeTruthy();
            expect(fieldSetEle.children[1].textContent?.includes("VS Code Sessions cannot be started because a necessary dependency is not installed: code-server."));
            expect(fieldSetEle.children[1].textContent?.includes("Please contact your system adminstrator for assistance."));

            expect(fieldSetEle.children[3].textContent).toBeTruthy();
            expect(fieldSetEle.children[3].textContent?.includes("More details about installing code-server can be found here."));
            expect(fieldSetEle.children[3].childElementCount).toBe(1);
            expect(fieldSetEle.children[3].children[0] as HTMLLinkElement).toHaveAttribute('href', 'https://docs.rstudio.com/ide/server-pro/vscode_sessions/installation.html');

            done();
          } catch (err) {
            done(err);
          }
        } }
        rpcUrlPrefix={ `${URL_PREFIX}/missing-components` }
      />);

    act(() => {
      ref.current?.launchProjectSession(null, DEFAULT_NAMES, WORKBENCHES);
    });
  };
  model.beginPoll(callback);
});
