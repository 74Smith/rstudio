import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import MockServer from './client/MockServer';
import { promises as fsp, createReadStream } from 'fs';
import path from 'path';
import React from 'react';
import DisplayModel from './client/DisplayModel';
import { OfflineModel } from './client/Model';
import { IModel } from './client/Interface';
import loadTestModels from './client/TestModelLoader';
import LaunchModal from './LaunchModal';

const modelData: IModel[] = [];

let scriptCode = '';

const PORT = 65100;
const URL_PREFIX = `http://localhost:${PORT}`;

describe('Resuming unknown image when unknown images are allowed', () => {
  const mockServer = new MockServer(PORT);
  
  beforeAll(async () => {
    Array.prototype.push.apply(modelData, await loadTestModels([ './test_resources/launcher_kubernetes_model.json' ]));
  
    // load in the launcher UI
  
    scriptCode = await fsp.readFile('../../../server/launcher/www-launcher/js/launcher.js', 'utf8');
  
    // Use a get_info response that allows unknown images
    mockServer.addHandler(/.*/g, (url, req, res) => {
      return new Promise((resolve, reject) => {
        req;
        console.log(`handling request for "${url.toString()}"`);
        const responseStream = createReadStream(path.resolve('./test_resources/launcher_get_info.json'));
        res.setHeader('Content-Type', 'application/json');
        responseStream.pipe(res);
        responseStream.on('error', reject);
        responseStream.on('end', () => {
          res.destroy();
          resolve();
        });
      });
    });
  
    await mockServer.listen();
  });
  
  afterAll(async () => {
    await mockServer.close();
  });
  
  beforeEach(() => {
    const script = document.createElement('script');
    script.innerHTML = scriptCode;
    script.type = 'text/javascript';
  
    document.head.appendChild(script);
  });
  
  test('test that launcherUi uses container_image instead of default_image', done => {
    const model = new OfflineModel('', modelData[0]);
    const callback = async (displayModel: DisplayModel) => {
      try {
        const ref = React.createRef<LaunchModal>();
        const output = render(
          <LaunchModal
            remote={ model }
            display={ displayModel }
            hideCancel={ false }
            ref={ ref }
            forceNav={ false }
            onError={ done }
          />,
        );
  
        const launcherUi = global.launcherUi;
        let launcherUiInstance: LauncherUI;
        global.launcherUi = jest.fn((...args) => { 
          // args[1] is the rpcUrlPrefix in launcher.ts
          // this is highly risky
          args[1] = URL_PREFIX;
          console.log(args);
          launcherUiInstance = launcherUi(...args); 
          launcherUiInstance.setOnLaunchSpecModified(() => {
            output.debug();
            try {
              expect(global.launcherUi).toHaveBeenCalled();
              let spec = launcherUiInstance.getLaunchSpec();
  
              // This code gets called multiple times over this test
              // We only care when the container_image has been updated
              // to match the container the session is using
              if (spec.container_image != 'test-image3')
                return;
              else
                launcherUiInstance.setOnLaunchSpecModified(() => {});
                
              let imageControl = launcherUiInstance.image;
              expect(spec.container_image).not.toEqual(imageControl.defaultImage);
              expect(spec.container_image).toEqual(imageControl.select.options[imageControl.select.selectedIndex].value);
              
              const index = imageControl.select.selectedIndex;
              const selectedImage = imageControl.select.options[index].value;
              const text = imageControl.select.options[index].text;
              
              expect(selectedImage).toEqual(spec.container_image);
              expect(text).toEqual(selectedImage + ' (current)');
              
              done();
            } catch (err) {
              done(err);
            }
          });
          return launcherUiInstance;
        });
  
        act(() => {
          ref.current?.resumeSession(modelData[0].sessions[0]);
        });
  
      } catch (err) {
        done(err);
      }
    };
    model.beginPoll(callback);
  });
});

describe('Resuming unknown image when unknown images are not allowed', () => {
  const mockServer = new MockServer(PORT);

  beforeAll(async () => {
    Array.prototype.push.apply(modelData, await loadTestModels([ './test_resources/launcher_kubernetes_model.json' ]));
  
    // load in the launcher UI
  
    scriptCode = await fsp.readFile('../../../server/launcher/www-launcher/js/launcher.js', 'utf8');
  
    // Use a get_info response that does *not* allow unknown images for the test below
    mockServer.addHandler(/.*/g, (url, req, res) => {
      return new Promise((resolve, reject) => {
        req;
        console.log(`handling request for "${url.toString()}"`);
        const responseStream = createReadStream(path.resolve('./test_resources/launcher_no_unknown_get_info.json'));
        res.setHeader('Content-Type', 'application/json');
        responseStream.pipe(res);
        responseStream.on('error', reject);
        responseStream.on('end', () => {
          res.destroy();
          resolve();
        });
      });
    });
  
    await mockServer.listen();
  });
  
  afterAll(async () => {
    await mockServer.close();
  });
  
  beforeEach(() => {
    const script = document.createElement('script');
    script.innerHTML = scriptCode;
    script.type = 'text/javascript';
  
    document.head.appendChild(script);
  });
  
  test('test that launcherUi uses default_image when unknown images arent allowed', done => {
    const model = new OfflineModel('', modelData[0]);
    const callback = async (displayModel: DisplayModel) => {
      try {
        const ref = React.createRef<LaunchModal>();
        const output = render(
          <LaunchModal
            remote={ model }
            display={ displayModel }
            hideCancel={ false }
            ref={ ref }
            forceNav={ false }
            onError={ done }
          />,
        );
  
        const launcherUi = global.launcherUi;
        let launcherUiInstance: LauncherUI;
        global.launcherUi = jest.fn((...args) => { 
          // args[1] is the rpcUrlPrefix in launcher.ts
          // this is highly risky
          args[1] = URL_PREFIX;
          console.log(args);
          launcherUiInstance = launcherUi(...args); 
          launcherUiInstance.setOnLaunchSpecModified(() => {
            output.debug();
            try {
              expect(global.launcherUi).toHaveBeenCalled();
              let spec = launcherUiInstance.getLaunchSpec();
              
              // Disable any potential future callbacks
              launcherUiInstance.setOnLaunchSpecModified(() => {});
                
              let imageControl = launcherUiInstance.image;
              expect(spec.container_image).toEqual(imageControl.defaultImage);
              expect(spec.container_image).toEqual(imageControl.select.options[imageControl.select.selectedIndex].value);
              
              const index = imageControl.select.selectedIndex;
              const selectedImage = imageControl.select.options[index].value;
              const text = imageControl.select.options[index].text;
              
              expect(selectedImage).toEqual(spec.container_image);
              expect(text).toEqual(selectedImage + ' (default)');
              
              done();
            } catch (err) {
              done(err);
            }
          });
          return launcherUiInstance;
        });
  
        act(() => {
          ref.current?.resumeSession(modelData[0].sessions[0]);
        });
  
      } catch (err) {
        done(err);
      }
    };
    model.beginPoll(callback);
  });
});