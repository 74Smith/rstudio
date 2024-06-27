import { createLaunchSpec } from '../client/DataFactories';
import LauncherClient from './LauncherClient';
import { promises as fsp } from 'fs';
import { InfoResult } from './LauncherModel';
import { RStudio, VSCode } from '../client/Workbenches';

const getInfo = async() => {
  return JSON.parse(await fsp.readFile('./test_resources/get_info/r_and_vs_kubernetes.json', 'utf8')) as InfoResult;
};

describe('Launcher client does not switch images when workbench is changed', () => {
  test('No existing session launch spec, no custom image', () => {
    const client = new LauncherClient({});

    client.spec = createLaunchSpec();

    client.spec.container_image = 'image1';
    client.workbench = RStudio;
    client.spec.cluster = 'Kubernetes';

    client.setWorkbench(VSCode);
    expect(client.spec.container_image).toBe('image1');

    client.setWorkbench(RStudio);
    expect(client.spec.container_image).toBe('image1');
  });

  test('Existing session launch spec, custom image', async () => {
    const client = new LauncherClient({});

    client.session = {
      id: '1',
      url: 'https://example.com',
      launch_parameters: createLaunchSpec()
    };
    client.session.launch_parameters.container_image = 'custom-image';

    client.info = await getInfo();

    client.spec = createLaunchSpec();
    client.spec.container_image = 'image1';
    client.workbench = RStudio;
    client.setCluster('Kubernetes');

    client.setWorkbench(VSCode);
    expect(client.spec.container_image).toBe('custom-image');

    client.setWorkbench(RStudio);
    expect(client.spec.container_image).toBe('custom-image');
  });
});
