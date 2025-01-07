import { createLaunchSpec } from '../client/DataFactories';
import LauncherClient from './LauncherClient';
import { promises as fsp } from 'fs';
import { InfoResult, createTestResourceLimit, createTestResourceProfile } from './LauncherModel';
import { JupyterLab, Positron, RStudio, VSCode, Workbenches } from '../client/Workbenches';

const getInfo = async(info = 'multi_workbench') => {
  return JSON.parse(await fsp.readFile(`./test_resources/get_info/${info}.json`, 'utf8')) as InfoResult;
};

const newClient = () => {
  const client = new LauncherClient({});
  client.aws.fetchedCredentials = true;
  client.databricks.fetchedCredentials = true;
  client.snowflake.fetchedCredentials = true;
  return client;
};

describe('Launcher client does not switch images when workbench is changed, same default cluster', () => {
  test('No existing session launch spec, no custom image', async () => {
    const client = newClient(); 

    client.info = await getInfo('r_and_vs_kubernetes');
    client.spec = createLaunchSpec();
    client.spec.cluster = 'Kubernetes';

    await client.init({ 
      workbench: RStudio
    });

    client.spec.container_image = 'image1';

    client.setWorkbench(VSCode);
    expect(client.spec.container_image).toBe('image1');

    client.setWorkbench(RStudio);
    expect(client.spec.container_image).toBe('image1');
  });

  test('Existing session launch spec, custom image', async () => {
    const client = newClient(); 

    client.info = await getInfo('r_and_vs_kubernetes');
    client.spec = createLaunchSpec();
    client.spec.cluster='Kubernetes';

    await client.init({
      workbench: VSCode,
      session: {
        id: '1',
        url: 'https://example.com',
        launch_parameters: { ...createLaunchSpec(), container_image: 'custom-image' }
      }
    });

    client.setWorkbench(VSCode);
    expect(client.spec.container_image).toBe('custom-image');

    client.setWorkbench(RStudio);
    expect(client.spec.container_image).toBe('custom-image');
  });
});

describe('Launcher client switches images when workbench is changed, workbench specifies default', () => {
  test('No existing session launch spec, no custom image', async () => {
    const client = newClient();

    client.info = await getInfo();
    client.spec = createLaunchSpec();
    client.spec.cluster = 'Kubernetes';
    client.spec.container_image = 'image1';

    await client.init({
      workbench: RStudio
    });

    client.setWorkbench(VSCode);
    expect(client.spec.container_image).toBe('vscode-image');

    // in this info, RStudio does not specify a default, so the image does not change
    client.setWorkbench(RStudio);
    expect(client.spec.container_image).toBe('vscode-image');

    client.setWorkbench(JupyterLab);
    expect(client.spec.container_image).toBe('jupyter-image');
  });

  test('Existing session launch spec, custom image, allow unknown images', async () => {
    const client = newClient();

    client.info = await getInfo();
    client.info.clusters[0].allowUnknownImages = true;
    client.spec = createLaunchSpec();

    await client.init({
      workbench: RStudio,
      session: {
        id: '1',
        url: 'https://example.com',
        launch_parameters: { 
          ...createLaunchSpec(),
          container_image: 'custom-image',
          cluster: 'Kubernetes' 
        }
      }
    });

    // RStudio workbench doesn't specify a default image
    client.setWorkbench(RStudio);
    expect(client.spec.container_image).toBe('custom-image');

    // setting the workbench will always change the default image
    // if the workbench specifies a default image
    client.setWorkbench(VSCode);
    expect(client.spec.container_image).toBe('vscode-image');

    // cluster doesn't change and no default image is specified
    client.setWorkbench(RStudio);
    expect(client.spec.container_image).toBe('vscode-image');
  });

  test('Existing session launch spec, custom image, disable unknown images', async () => {
    const client = newClient();

    client.info = await getInfo();
    client.spec = createLaunchSpec();

    await client.init({
      workbench: RStudio,
      session: {
        id: '1',
        url: 'https://example.com',
        launch_parameters: { 
          ...createLaunchSpec(),
          container_image: 'custom-image',
          cluster: 'Kubernetes' // has to be Kubernetes because it allows custom-images
        }
      }
    });

    client.setWorkbench(VSCode);
    expect(client.spec.container_image).toBe('vscode-image');

    // workbench does not specify a default image
    // and the cluster does not change
    client.setWorkbench(RStudio);
    expect(client.spec.container_image).toBe('vscode-image');
  });
});

test('Workbenches with no default clusters should fallback to the first available default', async () => {
  const client = newClient();

  client.info = await getInfo();

  // remove default clusters from info
  for (const [ , workbench ] of Object.entries(client.info.workbenches)) {
    workbench.default_cluster = '';
  }

  // remove RStudio from Kubernetes (clusters[0]) cluster's available workbenches
  client.info.clusters[0].workbenches[RStudio].supports_adhoc_jobs = false;
  client.info.clusters[0].workbenches[RStudio].supports_interactive_sessions = false;

  client.spec = createLaunchSpec();

  await client.init({ 
    workbench: ''
  });

  expect(client.spec.cluster).toBe('');

  client.setWorkbench(RStudio);
  expect(client.spec.cluster).toBe('Local');

  client.setWorkbench(VSCode);
  expect(client.spec.cluster).toBe('Kubernetes');
});

test('If workbench cluster does not support images then ensure spec has no image when switching workbenches', async () => {
  const client = newClient();

  client.info = await getInfo();

  // set RStudio and Positron to not support images
  // leave the others to check that workbench-default images are still set
  for (const [ name, workbench ] of Object.entries(client.info.workbenches)) {
    switch (name) {
    case RStudio:
    case Positron:
      workbench.default_cluster = 'Local';
      break;
    }
  }

  // enable sessions for all workbenches
  for (const workbench of Object.values(client.info.clusters[1].workbenches)) {
    workbench.supports_interactive_sessions = true;
  }

  client.spec = createLaunchSpec();

  await client.init({ 
    workbench: ''
  });

  debugger;

  expect(client.spec.cluster).toBe('');

  for (const workbench of Workbenches) {
    client.setWorkbench(workbench);
    switch (workbench) {
    case RStudio:
    case Positron:
      expect(client.spec.cluster).toBe('Local');
      expect(client.spec.container_image).toBe('');
      continue;
    }
    expect(client.spec.cluster).toBe('Kubernetes');
    expect(client.spec.container_image).not.toBe('');
  }
});

test('Launcher invalidates spec if cluster requires an image and none is supplied', async () => {
  const client = newClient();

  client.info = await getInfo();

  client.spec.container_image = '';

  expect(client.validateLaunchSpec().length).toBe(1);
  expect(client.canStartSession()).toBe(false);
});

test('Launcher should determine a default image if there are no defaults specified anywhere', async () => {
  const client = newClient();

  client.info = await getInfo();
  for (const [ , workbench ] of Object.entries(client.info.workbenches)) {
    workbench.default_image = '';
  }
  for (const cluster of client.info.clusters) {
    cluster.defaultImage = '';
  }

  client.spec = createLaunchSpec();
  client.spec.cluster = 'Kubernetes';

  await client.init({ 
    workbench: RStudio
  });

  expect(client.spec.container_image).not.toBe('');
  expect(client.validateLaunchSpec().length).toBe(0);
  expect(client.canStartSession()).toBe(true);
});

describe('Slurm queue selection behavior', () => {
  test('Slurm profile with no queue (partition) should be valid, fallback to cluster default / first available', async () => {
    const client = newClient();

    const info = await getInfo('resource_profiles_with_queues');
    delete info.clusters[0].resourceProfiles![0].queue;
    client.info = client.postProcessInfo(info);

    client.spec = createLaunchSpec();
    client.spec.cluster = 'Slurm';

    await client.init({ 
      workbench: RStudio
    });

    expect(client.getCluster()!.resourceProfiles![0].valid).toBe(true);
    expect(client.spec.resource_profile).toBe('default');

    // first available queue is "normal" in this info
    expect(client.spec.queues).toEqual([ 'normal' ]);
  });

  test('Slurm profile with (somehow) empty queue (partition) should also be valid, fallback to cluster default / first available', async () => {
    const client = newClient();

    const info = await getInfo('resource_profiles_with_queues');
    info.clusters[0].resourceProfiles![0].queue = '';
    client.info = client.postProcessInfo(info);

    client.spec = createLaunchSpec();
    client.spec.cluster = 'Slurm';

    await client.init({ 
      workbench: RStudio
    });

    expect(client.getCluster()!.resourceProfiles![0].valid).toBe(true);
    expect(client.spec.resource_profile).toBe('default');
    expect(client.spec.queues).toEqual([ 'normal' ]);
  });

  test('Slurm valid profile with a valid queue (partition) should set spec queues', async () => {
    const client = newClient();

    const info = await getInfo('resource_profiles_with_queues');
    client.info = client.postProcessInfo(info);

    client.spec = createLaunchSpec();
    client.spec.cluster = 'Slurm';

    await client.init({ 
      workbench: RStudio
    });

    expect(client.getCluster()!.resourceProfiles![0].valid).toBe(true);
    expect(client.spec.resource_profile).toBe('default');
    expect(client.spec.queues).toEqual([ 'interactive' ]);
  });

  test('Slurm profile with an invalid queue (partition) should be invalid, first valid profile selected', async () => {

    const client = newClient();

    const info = await getInfo('resource_profiles_with_queues');
    info.clusters[0].resourceProfiles![0].queue = 'invalid';
    client.info = client.postProcessInfo(info);

    client.spec = createLaunchSpec();
    client.spec.cluster = 'Slurm';

    await client.init({ 
      workbench: RStudio
    });

    expect(client.getCluster()!.resourceProfiles![0].valid).toBe(false);
    
    // default is no longer valid in this example
    expect(client.spec.resource_profile).toBe('small');
    expect(client.spec.queues).toEqual([ 'batch' ]);
    
  });

  test('Slurm cluster with an invalid queue (partition) should select first available', async () => {
    const client = newClient();

    const info = await getInfo('resource_profiles_with_queues');
    info.clusters[0].defaultQueue = 'invalid';

    // delete all of the default queues from the profiles
    for (const profile of info.clusters[0].resourceProfiles!) {
      delete profile.queue;
    }
    client.info = client.postProcessInfo(info);

    client.spec = createLaunchSpec();
    client.spec.cluster = 'Slurm';

    await client.init({ 
      workbench: RStudio
    });

    expect(client.spec.queues).toEqual([ 'normal' ]);
  });
});

test('Launcher client changes the spec image when the cluster changes', async () => {
  const client = newClient(); 

  client.info = await getInfo('slurm_and_k8s_images');
  client.spec = createLaunchSpec();
  client.spec.cluster = 'Kubernetes';

  await client.init({ 
    workbench: RStudio
  });

  expect(client.spec.container_image).toBe('66.dkr.ecr.us-west-2.amazonaws.com/infra-docker:rstudio-workbenchsession-85.1');
  let cluster = client.getCluster('Kubernetes');
  if (!cluster) { throw Error('Kubernetes cluster not found'); }
  expect(client.getAvailableImages(cluster).length).toBe(1);

  client.setCluster('Slurm');
  expect(client.spec.container_image).toBe('default.simg');

  cluster = client.getCluster('Slurm');
  if (!cluster) { throw Error('Slurm cluster not found'); }
  expect(client.getAvailableImages(cluster).length).toBe(5);

  client.setCluster('Kubernetes');
  expect(client.spec.container_image).toBe('66.dkr.ecr.us-west-2.amazonaws.com/infra-docker:rstudio-workbenchsession-85.1');

});

describe('Launcher client clears the resource profile if there are no resource profiles on the selected cluster', () => {

  test('Selected editor defaults to Cluster with no profiles', async () => {
    const client = newClient(); 

    // this is a model directly from the customer who reported the initial issue under test for this test
    client.info = await getInfo('k8s_profiles_local_noprofiles');

    // place resource profiles on the k8s cluster, which doesn't have one by default in the multi_workbench model
    client.spec = createLaunchSpec();
    client.spec.cluster='Kubernetes';

    await client.init({ workbench: RStudio });

    expect(client.spec.cluster).toBe('Local');
    expect(client.spec.resource_profile).toBe('');

    client.setCluster('Kubernetes');
    expect(client.spec.resource_profile).toBe('rstudio_04_064');

    client.setCluster('Local');
    expect(client.spec.resource_profile).toBe('');
  });

  test('Selected editor defaults to Cluster with a list of profiles', async () => {
    const client = newClient(); 

    // this is a model directly from the customer who reported the initial issue under test for this test
    client.info = await getInfo('k8s_profiles_local_noprofiles');

    // place resource profiles on the k8s cluster, which doesn't have one by default in the multi_workbench model
    client.spec = createLaunchSpec();
    client.spec.cluster='Kubernetes';

    await client.init({ workbench: Positron });

    expect(client.spec.cluster).toBe('Kubernetes');
    expect(client.spec.resource_profile).toBe('rstudio_04_064');

    client.setCluster('Local');
    expect(client.spec.resource_profile).toBe('');

    client.setCluster('Kubernetes');
    expect(client.spec.resource_profile).toBe('rstudio_04_064');
  });
});
