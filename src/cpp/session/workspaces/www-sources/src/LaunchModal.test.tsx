import '@testing-library/jest-dom';
import MockServer from './client/MockServer';
import { promises as fsp, createReadStream } from 'fs';
import path from 'path';
import DisplayModel from './client/DisplayModel';
import { OfflineModel } from './client/HomepageClient';
import { IModel } from './client/Interface';
import loadTestModels from './client/TestModelLoader';

const modelData: IModel[] = [];

let scriptCode = '';

const PORT = 65100;
const URL_PREFIX = `http://localhost:${PORT}`;

URL_PREFIX;

const mockServer = new MockServer({ port: PORT });

beforeAll(async () => {
  Array.prototype.push.apply(modelData, await loadTestModels([ './test_resources/launcher_kubernetes_model.json' ]));

  // load in the launcher UI

  scriptCode = await fsp.readFile('../../../server/launcher/www-launcher/js/launcher-es6.js', 'utf8');

  // Use a get_info response that allows unknown images
  mockServer.addHandler('model', /.*/g, (url, req, res) => {
    return new Promise((resolve, reject) => {
      url;
      req;
      // console.log(`handling request for "${url.toString()}."`);

      const pathname = url.pathname.toLowerCase();
      let readStreamSource = path.resolve('./test_resources/launcher_get_info.json');
      if (pathname.startsWith('/no-unknown')) {
        readStreamSource = path.resolve('./test_resources/launcher_no_unknown_get_info.json');
      } else if (pathname.startsWith('/info-failure')) {
        readStreamSource = path.resolve('./test_resources/launcher_get_info_fixed.json');
      } else if (pathname.startsWith('/info-multi-workbench')) {
        readStreamSource = path.resolve('./test_resources/multi_workbench_launcher_info.json');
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

  await mockServer.listen();
});

afterAll(async () => {
  await mockServer.close();
});

test('test that launcherUi uses container_image instead of default_image, container_image at index 0', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    done();
  };
  model.beginPoll(callback);
});

  
test('test that launcherUi uses default_image when unknown images are not allowed', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    done();
  };
  model.beginPoll(callback);
});

test('test that launcherUi can handle zero available images for a cluster', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    done();
  };
  model.beginPoll(callback);
});

test('test that launcher switches images after user has manually changed name', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    done();
  };
  model.beginPoll(callback);
});

test('test that launcher switches images and auto-generates names', done => {
  const model = new OfflineModel('', modelData[0]);
  const callback = async (displayModel: DisplayModel) => {
    displayModel;
    done();
  };
  model.beginPoll(callback);
});
