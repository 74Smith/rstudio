import { JupyterLab, JupyterNotebook, RStudio, Workbenches } from '../client/Workbenches';
import { Image, Cluster, InfoResult, LaunchSpec, ResourceLimit, ShowClusterType, ShowClusterTypes, WorkbenchInfo, ResourceProfile } from './LauncherModel';
import { Evt } from '../client/evt';
import HomepageClient from '../client/HomepageClient';
import { IRecentProject, ISession } from '../client/Interface';
import { prettifyName } from '../client/Formatter';
import { Databricks } from '../credentials/Databricks';
import { Snowflake } from '../credentials/Snowflake';
import { AWS } from '../credentials/AWS';
import { handle401 } from '../client/Navigation';

export function fieldName(type: string){
  let name = '';
  switch(type) {
  case 'cpuCount':
    name = 'CPUs';
    break;
  case 'cpuTime':
    name = 'CPU Time';
    break;
  case 'memory':
    name = 'Memory';
    break;
  case 'memorySwap':
    name = 'Swap';
    break;
  default:
    // unknown type - must be plugin specific
    name = type;
    break;
  }
  return name;
}

export function idName(type: string) {
  const formatted = fieldName(type);
  return formatted.replaceAll(' ', '_').toLowerCase();
}

export function resourceUnits(limitType: string) {
  let units = '';
  switch(limitType) {
  case 'cpuCount':
    units = 'CPUs';
    break;
  case 'memory':
  case 'memorySwap':
    units = 'GB';
    break;
  }
  return units;
}

export function formatNumber(num: string, units: string) {
  if (!num) return num;

  let parsed = Number(num);
  if (Number.isNaN(parsed)) {
    return num;
  }
  // Launcher gives us limits in MB, so we need to convert them when
  // using GB for the UI.
  if (units === 'GB') {
    parsed = parsed / 1024.0;
  }
  // Format with *up to* -- but hopefully fewer than -- two decimal places.
  return Number(parsed.toFixed(2)).toString();
}

export function unFormatNumber(num: string, units: string) {
  const parsed = Number(num);
  if (Number.isNaN(parsed)) {
    return num;
  }
  if (units === 'GB') {
    return String(parsed * 1024.0);
  }
  return String(parsed);
}

export function validateInput(type: string, value?: string, maxValue?: string, units?: string): string | undefined {

  // It's okay to enter nothing as that'll just result in default behavior
  if (typeof value === 'undefined' || value === '') {
    return;
  }

  // First, make sure it's a number
  const num = Number(value);
  if (Number.isNaN(num)) { return 'Enter a number.'; }

  // negatives don't make any sense for any resource limit
  // zero doesn't make sense for most
  let allowZero = false;
  switch(type) {
  case 'cpuCount':
  case 'cpuTime':
  case 'memory':
  case 'memorySwap':
    allowZero = false;
    break;
  default:
    // unknown type - must be plugin specific
    allowZero = true;
    break;
  }

  if (num < 0) { return 'Enter a positive number.'; }

  if (!allowZero && num == 0) { return 'Enter a number greater than 0.'; }

  // Validate the maximum value (but only if we have one)
  if (typeof maxValue === 'string' && typeof units === 'string') {
    const max = Number(maxValue);
    if (!Number.isNaN(max) && num > max) {
      return `Enter a maximum of ${maxValue} ${units}.`;
    }
  }

  return; 
}

const LAST_USED_IMAGES = 'last-used-images';

interface LauncherClientEvents {
  'get-info': (info: InfoResult) => void
  'spec-updated': (spec: LaunchSpec) => void
  'info-updated': (info: InfoResult) => void
  'can-start': (start: boolean) => void
  'set-workbench': (workbench: typeof Workbenches[number]) => void
  'set-project': (project?: IRecentProject) => void
  'error': (err: Error) => void
  'fatal': (err: string) => void
}

interface LauncherClientProps {
  homepageClient?: HomepageClient
  csrfToken?: string
  rpcUrlPrefix?: string
}

export type Session = Pick<ISession, 'id' | 'url' | 'launch_parameters'>

interface LauncherClientInitProps {
  project?: IRecentProject
  workbenches?: string[]
  workbench?: string
  defaultNames?: string[]
  session?: Session
}

export default class LauncherClient extends Evt<LauncherClientEvents> {

  csrfToken?: string;
  rpcUrlPrefix = '../../../';

  info?: InfoResult;
  spec: LaunchSpec = {
    cluster: '',
    container_image: '',
    default_image: '',
    container_images: [],
    placement_constraints: [],
    queues: [],
    name: 'New Session',
    resource_limits: []
  };
  session?: Session; 
  customName = false;

  sessionPrereqs: Record<string, boolean> = { 
    lang: true,
    allowInsecure: true
  };

  workbench = '';

  homepageClient?: HomepageClient;
  project?: IRecentProject;
  defaultNames: string[] = [];
  workbenches?: string[] = [];

  aws = new AWS();
  databricks = new Databricks();
  snowflake = new Snowflake();

  // Store the last container image selected per cluster.
  protected lastUsedImages: Record<string, string> = JSON.parse(window.localStorage.getItem(LAST_USED_IMAGES) || '{}') as Record<string, string>;

  constructor({
    homepageClient,
    csrfToken,
    rpcUrlPrefix
  }: LauncherClientProps) {
    super();

    this.homepageClient = homepageClient;

    if (csrfToken) {
      this.csrfToken = csrfToken;
    } else {
      // Read the CSRF token from the document head
      const token = document.querySelector('meta[name="rs-csrf-token"]')?.getAttribute('content');
      if (token) { this.csrfToken = token; }
    }

    if (rpcUrlPrefix) {
      this.rpcUrlPrefix = rpcUrlPrefix.replace(/\/$/, '') + '/';
    }

    this.aws.on('set-active-credential', role => {
      if (!this.aws.use) { 
        this.updateLaunchSpec({ aws_role: undefined });
        return;
      }
      this.updateLaunchSpec({ aws_role: role });
    });
    this.aws.on('set-use-credential', use => {
      if (use && !this.aws.canUse()) { this.updateLaunchSpec({ aws_role: undefined }); }
    });
    this.databricks.on('set-active-credential', instance => {
      if (!this.databricks.use) { 
        this.updateLaunchSpec({ databricks_instance: undefined });
        return;
      }
      this.updateLaunchSpec({ databricks_instance: instance });
    });
    this.databricks.on('set-use-credential', use => {
      if (use && !this.databricks.canUse()) { this.updateLaunchSpec({ databricks_instance: undefined }); }
    });
    this.snowflake.on('set-active-credential', uid => {
      if (!this.snowflake.use) { 
        this.updateLaunchSpec({ snowflake_account: undefined, snowflake_role: undefined });
        return;
      }
      const [ , role ] = this.snowflake.getCredential(uid);
      if (!role) {
        this.updateLaunchSpec({ snowflake_account: undefined, snowflake_role: undefined });
        return;
      }
      this.updateLaunchSpec({ snowflake_account: role.account_id, snowflake_role: role.name });
    });
    this.snowflake.on('set-use-credential', use => {
      if (use && !this.snowflake.canUse()) { 
        this.updateLaunchSpec({ snowflake_account: undefined, snowflake_role: undefined });
      }
    });
  }

  async init({
    project,
    workbenches,
    workbench,
    defaultNames,
    session
  }: LauncherClientInitProps) {
    this.session = session;
    this.spec = { ...this.spec, ...session?.launch_parameters };
    this.customName = false;
    
    if (workbenches?.length) { this.workbenches = workbenches; }
    if (defaultNames?.length) { this.defaultNames = defaultNames; }
    if (project) {
      this.spec.name = `${project.name} Session`;
      this.project = project;
    }

    await this.aws.init();
    await this.databricks.init();
    await this.snowflake.init();

    if (![ JupyterLab, JupyterNotebook ].includes(workbench || '')) {
      if (this.spec.aws_role) {
        this.aws.setActiveCredential(this.spec.aws_role);
      }

      if (this.spec.databricks_instance) {
        this.databricks.setActiveCredential(this.spec.databricks_instance);
      }

      const snowflakeRoleUid = this.snowflake.getSnowflakeCredUid(this.spec.snowflake_account, this.spec.snowflake_role);
      if (snowflakeRoleUid) {
        this.snowflake.setActiveCredential(snowflakeRoleUid);
      }
    }

    if (!this.info) {
      this.info = await this.getInfo();

      this.aws.setUseCredential(true);
      this.databricks.setUseCredential(true);
      this.snowflake.setUseCredential(true);

      if (!this.info) { return; }
    }

    if (!this.workbenches?.length) {
      this.workbenches = Object.keys(this.info?.workbenches || {});
    }

    if (workbench) { 
      this.spec.name = this.getDefaultName(workbench);
      this.setWorkbench(workbench);
    } else if (workbenches?.length === 1) {
      this.spec.name = this.getDefaultName(workbenches[0]);
      this.setWorkbench(workbenches[0]);
    } else {
      const favoriteWorkbench = this.homepageClient?.getFavoriteWorkbench(workbenches);
      if (favoriteWorkbench) {
        this.spec.name = this.getDefaultName(favoriteWorkbench);
        this.setWorkbench(favoriteWorkbench);
      }
    }

    if (!this.spec.cluster && this.info?.clusters.at(0)) {
      this.setCluster(this.info.clusters[0].name);
    } else if (this.session?.launch_parameters.cluster || this.spec.cluster) {
      // force an update by clearing the cluster and setting it again
      const clusterName = this.session?.launch_parameters.cluster || this.spec.cluster;
      this.spec.cluster = '';
      this.setCluster(clusterName);
    }

    this.fire('spec-updated', this.spec);
    this.fire('info-updated', this.info);
  }

  setCluster(clusterName: string) {
    if (this.spec.cluster === clusterName) { return; }

    const cluster = this.getCluster(clusterName);
    if (!cluster) { return; }

    this.spec = { 
      ...this.spec,
      cluster: clusterName,
      placement_constraints: [],
      resource_limits: [],
      resource_profile: '',
      container_image: ''
    };

    if (cluster.resourceProfiles) {
      const firstValidProfile = cluster.resourceProfiles.find(profile => profile.valid ?? true);
      if (firstValidProfile) {
        this.spec.resource_profile = firstValidProfile.name;
      }
    }

    // if unknown images are allowed, then use the image directly from the session if it's there
    if (cluster.supportsContainers) {
      if (cluster.allowUnknownImages && this.session?.launch_parameters.container_image) {
        this.spec.container_image = this.session.launch_parameters.container_image;
      } else {
        const defaultImage = this.getDefaultImage();
        if (defaultImage) { this.spec.container_image = defaultImage; }
      }
    }

    const profile = this.getProfile();
    if (profile?.name) {
      this.spec.resource_profile = profile.name;
    }
    if (profile?.limits?.length) {
      this.spec.resource_limits.push(...profile.limits.map(limit => ({ ...limit })));
    }

    let queue = '';
    if (profile?.queue) {
      // this ignores empty queues
      queue = profile.queue;
    } else if (cluster.defaultQueue) {
      queue = cluster.defaultQueue;
    }
    if (queue && cluster.queues?.find(q => q === queue)) {
      this.spec.queues = [ queue ];
    } else {
      // use first available if none is found in existing queues
      const firstAvailableQueue = cluster.queues?.at(0);
      this.spec.queues = firstAvailableQueue ? [ firstAvailableQueue ] : [];
    }

    this.fire('can-start', this.canStartSession());
    this.fire('spec-updated', this.spec);
  }

  getCluster(clusterName = this.spec.cluster) {
    return this.getAvailableClusters().find(cluster => cluster.name === clusterName);
  }

  setProject(project?: IRecentProject) {
    this.project = project;
    this.fire('set-project', project);
  }

  setWorkbench(workbench: typeof Workbenches[number]) {
    if (this.workbench === workbench) { return; }

    this.workbench = workbench;

    const updates: Partial<LaunchSpec> = {};

    if ([ JupyterLab, JupyterNotebook ].includes(workbench)) {
      // clear the spec of any credential
      updates.aws_role = undefined;
      updates.databricks_instance = undefined;
      updates.snowflake_role= undefined;
      updates.snowflake_account = undefined;
    }

    if (!this.customName) {
      updates.name = this.getDefaultName(workbench);
    }

    const workbenchInfo = this.info?.workbenches?.[workbench];
    if (workbenchInfo) {
      const workbenchAvailable = workbenchInfo.lang?.available ?? true;
      const allowInsecure = (workbenchInfo.allow_insecure_context ?? true) ? true : window.isSecureContext;
      this.updateSessionPrereqs({ 
        lang: workbenchAvailable, 
        allowInsecure
      });
      
      if (workbenchInfo.default_cluster) {
        this.setCluster(workbenchInfo.default_cluster);
      } else {
        const availableClusters = this.getAvailableClusters(workbench);
        this.setCluster(availableClusters[0].name);
      }

      const cluster = this.getCluster();
      if (cluster?.supportsContainers) {
        const workbenchDefaultImage = workbenchInfo.default_image;
        if (workbenchDefaultImage) {
          updates.container_image = workbenchDefaultImage;
        }
      }
    }

    if (!this.spec.cluster) {
      const availableClusters = this.getAvailableClusters(workbench);
      this.setCluster(availableClusters[0].name);
    }

    if (Object.keys(updates).length) {
      this.updateLaunchSpec(updates);
    }

    this.fire('set-workbench', workbench);
  }

  setImage(image?: string) {
    const cluster = this.getCluster();
    if (!cluster?.supportsContainers) { return; }

    const updates: { container_image?: string } = {};

    if (cluster.supportsContainers) {
      if (cluster.allowUnknownImages) {
        updates.container_image = image; 
      } else {
        const availableImages = this.getAvailableImages(cluster);
        if (!availableImages.find(img => img.image === image)) { return; }
        updates.container_image = image;
      }
    }

    this.updateLaunchSpec(updates);
  }

  getDefaultImage() {
    const cluster = this.getCluster();
    if (!cluster?.supportsContainers) { return; };

    const workbenchDefaultImage = this.info?.workbenches[this.workbench]?.default_image;
    if (workbenchDefaultImage) { return workbenchDefaultImage; }

    const availableImages = this.getAvailableImages(cluster);

    const lastUsedImages = this.getLastUsedImages() || {};
    const lastUsedImage = lastUsedImages[cluster.name];
    if (lastUsedImage && availableImages.find(image => image.image === lastUsedImage)) {
      return lastUsedImage;
    }

    if (cluster.defaultImage) {
      return cluster.defaultImage;
    }

    const firstAvailableImage = availableImages.at(0);
    if (firstAvailableImage) { return firstAvailableImage.image; }
  }

  setProfile(profile: string) {
    const resourceProfile = this.getProfile(profile);
    const updates: Partial<LaunchSpec> = { 
      resource_profile: profile 
    };
    if (resourceProfile) {
      if (resourceProfile.limits?.length) {
        updates.resource_limits = resourceProfile.limits.map(limit => ({ ...limit }));
      }

      if (resourceProfile.placementConstraints?.length) {
        updates.placement_constraints = resourceProfile.placementConstraints.map(con => ({ ...con }));
      }

      if (resourceProfile.queue) {
        // this ignores empty queues
        const cluster = this.getCluster();
        if (cluster?.queues?.find(queue => queue === resourceProfile.queue)) {
          updates.queues = [ resourceProfile.queue ];
        }
      }
    }

    this.updateLaunchSpec(updates);
  }

  setName(name: string) {
    this.customName = true;
    this.updateLaunchSpec({ name });
  }

  getProfile(profile = this.spec.resource_profile) {
    if (!this.spec.cluster || !this.info) { return; }

    const cluster = this.info.clusters.find(cluster => cluster.name === this.spec.cluster);
    if (!cluster) { return; }

    if (!cluster.resourceProfiles?.length || !profile) {
      const defaultProfile = cluster.resourceProfiles?.find(resourceProfile => resourceProfile.name.toLowerCase() === 'default');
      return { 
        name: '',
        ...defaultProfile,
        limits: (defaultProfile?.limits || cluster.resourceLimits || []).map(limit => ({ ...limit })),
        placementConstraints: (defaultProfile?.placementConstraints || cluster.placementConstraints || []).map(con => ({ ...con }))
      };
    }

    const resourceProfile = cluster.resourceProfiles.find(resourceProfile => resourceProfile.name === profile);
    if (!resourceProfile) { return; }

    return resourceProfile;
  }
  
  validateProfile(cluster: Cluster, profile: ResourceProfile) {
    for (const baseLimit of cluster.resourceLimits || []) {
      if (typeof baseLimit.maxValue !== 'string') { continue; }

      const profileLimit = profile.limits.find(limit => limit.type === baseLimit.type);
      if (!profileLimit) { continue; }

      if (typeof profileLimit.defaultValue === 'string' && 
          Number(profileLimit.defaultValue) > Number(baseLimit.maxValue)) { return false; }

      if (typeof profileLimit.value === 'string' && 
          Number(profileLimit.value) > Number(baseLimit.maxValue)) { return false; }
    }
    
    if (profile.queue && !cluster.queues?.find(queue => queue === profile.queue)) {
      return false;
    }

    return true;
  }

  canStartSession() {
    if (this.validateLaunchSpec().length) { return false; }

    for (const key in this.sessionPrereqs) {
      if (!this.sessionPrereqs[key]) { return false; }
    }

    const credentials = [ this.spec.aws_role, this.spec.databricks_instance, this.snowflake.getSnowflakeCredUid(this.spec.snowflake_account, this.spec.snowflake_role) ];
    for (const [ index, provider ] of [ this.aws, this.databricks, this.snowflake ].entries()) {
      if (!credentials[index]) { continue; }
      if (!provider.use) { continue; }
      if (!provider.canUse(credentials[index])) { return false; }
    }

    return true;
  }

  getDefaultName(workbench: string) {
    if (this.workbenches?.length && this.defaultNames?.length) {
      const index = this.workbenches.indexOf(workbench);
      const defaultName = this.defaultNames.at(index);
      if (defaultName) { return defaultName; }
    }
    return `${workbench} ${workbench === RStudio ? 'Pro' : ''} Session`;
  }

  getAvailableClusters(workbench = this.workbench, showType: ShowClusterType = ShowClusterTypes.Interactive) {
    if (!workbench) { return []; }

    // Filter out the clusters to only show the available clusters for this selected workbench
    const filter = (cluster: Cluster, property: keyof WorkbenchInfo) =>  {
      const workbenchInfo = cluster.workbenches[workbench];
      if (workbenchInfo) {
        return workbenchInfo[property];
      }
      return false;
    };

    let result: Cluster[] = [];
    if (!this.info) { return result; }

    switch (showType) {
    case ShowClusterTypes.Interactive:
      result = this.info.clusters.filter(cluster => filter(cluster, 'supports_interactive_sessions'));
      break;
    case ShowClusterTypes.NonInteractive:
      result = this.info.clusters.filter(cluster => filter(cluster, 'supports_adhoc_jobs'));
      break;
    default:
      result = [
        ...this.info.clusters.filter(cluster => filter(cluster, 'supports_interactive_sessions')),
        ...this.info.clusters.filter(cluster => filter(cluster, 'supports_adhoc_jobs'))
      ];
      break;
    }

    // this is a fatal configuration, and would prevent users from launching any sessions
    if (!result.length) {
      this.fire('fatal', `There are no available clusters for workbench ${workbench}. Please contact your administrator to resolve this issue.`);
    }

    // Sort the clusters so they're always displayed in the same order
    result.sort((a:Cluster, b:Cluster) => a.name.localeCompare(b.name));
    return result; 
  }

  getAvailableImages(cluster: Cluster, workbench = this.workbench, showType: ShowClusterType = ShowClusterTypes.Interactive) {
    if (!workbench) { return []; }

    const filter = (image: Image, property: keyof WorkbenchInfo) =>  {
      const workbenchInfo = image.workbenches[workbench];
      if (workbenchInfo) {
        return workbenchInfo[property];
      }
      return false;
    };
    let result: Image[] = [];
    switch (showType) {
    case ShowClusterTypes.Interactive:
      result = cluster.images.filter(cluster => filter(cluster, 'supports_interactive_sessions'));
      break;
    case ShowClusterTypes.NonInteractive:
      result = cluster.images.filter(cluster => filter(cluster, 'supports_adhoc_jobs'));
      break;
    case ShowClusterTypes.All:
    default:
      result = [
        ...cluster.images.filter(cluster => filter(cluster, 'supports_interactive_sessions')),
        ...cluster.images.filter(cluster => filter(cluster, 'supports_adhoc_jobs'))
      ];
      break;
    }

    result.sort((a: Image, b: Image) => a.image.localeCompare(b.image));

    return result;
  }

  updateLaunchSpec(updates: Partial<LaunchSpec>) {
    this.spec = { ...this.spec, ...updates };
    this.fire('can-start', this.canStartSession());
    this.fire('spec-updated', this.spec);
  }

  setResourceLimit(type: string, value?: string) {
    if (typeof value === 'undefined') { return; } 
       
    const updates = {
      type,
      value
    };

    const cluster = this.getCluster();
    const profile = this.getProfile();
    const allLimits = [ ...cluster?.resourceLimits || [], ...profile?.limits || [] ];
    if (!allLimits.find(limit => limit.type === type)) {
      return;
    }

    let error: string | undefined;
    const existingLimitIndex = this.spec.resource_limits.findIndex(limit => limit.type === type);
    if (existingLimitIndex === -1) {
      this.spec.resource_limits.push(updates);
      const clusterLimit = { ...this.getResourceLimit(type), ...updates };
      const units = resourceUnits(clusterLimit.type);
      error = validateInput(clusterLimit.type, clusterLimit.value, clusterLimit.maxValue, units);
    } else {
      const updatedLimit = { ...this.spec.resource_limits[existingLimitIndex], ...updates };
      const clusterLimit = { ...this.getResourceLimit(type), ...updatedLimit };
      this.spec.resource_limits[existingLimitIndex] = updatedLimit;
      this.spec.resource_limits = [ ...this.spec.resource_limits ];
      const units = resourceUnits(clusterLimit.type);
      error = validateInput(clusterLimit.type, clusterLimit.value, clusterLimit.maxValue, units);
    }

    // set the value anyway since the user is expecting to see an updated value in the input
    // the spec won't pass final validation before launching either way
    this.fire('can-start', this.canStartSession());
    this.fire('spec-updated', this.spec);

    return error;
  }

  getResourceLimit(type: string) {
    const existingLimit = this.spec.resource_limits.find(limit => limit.type === type);
    if (!existingLimit) { return; }

    const cluster = this.getCluster();
    const profile = this.getProfile();
    const allLimits = [ ...cluster?.resourceLimits || [], ...profile?.limits || [] ];
    const foundLimits = allLimits.filter(limit => limit.type === type);

    const result = { ...existingLimit };
    for (const clusterLimit of foundLimits) {
      // profile limits always come after cluster limits
      // so they take precedence if they include max and default values
      if (typeof clusterLimit.maxValue === 'string') {
        result.maxValue = clusterLimit.maxValue;
      }
      if (typeof clusterLimit.defaultValue === 'string') {
        result.defaultValue = clusterLimit.defaultValue;
      }
    }
    return result;
  }

  setPlacementConstraint(name: string, value?: string) {
    if (typeof value === 'undefined') { return; } 

    const updates = {
      name,
      value
    };

    const cluster = this.getCluster();
    if (cluster) {
      if (cluster.placementConstraints && !cluster.placementConstraints.find(pc => pc.name === name)) {
        return;
      }
    }

    const existingConstraintIndex = this.spec.placement_constraints.findIndex(pc => pc.name === name);
    if (existingConstraintIndex === -1) {
      this.spec.placement_constraints.push(updates);
      this.fire('can-start', this.canStartSession());
      this.fire('spec-updated', this.spec);
      return;
    }

    const updatedConstraint = { ...this.spec.placement_constraints[existingConstraintIndex], ...updates };
    this.spec.placement_constraints[existingConstraintIndex] = updatedConstraint;
    this.spec.placement_constraints = [ ...this.spec.placement_constraints ];
    this.fire('can-start', this.canStartSession());
    this.fire('spec-updated', this.spec);
  }

  getPlacementConstraint(name: string) {
    let existingConstraint = this.spec.placement_constraints.find(constraint => constraint.name === name);
    if (!existingConstraint) { 
      // see if the resource profile has one
      const profile = this.getProfile();
      if (profile) {
        existingConstraint = profile.placementConstraints?.find(constraint => constraint.name === name);
      }
    }
    if (!existingConstraint) {
      // see if the cluster has one
      const cluster = this.getCluster();
      if (cluster) {
        existingConstraint = cluster.placementConstraints?.find(constraint => constraint.name === name);
      }
    }
    return existingConstraint;
  }

  getPlacementConstraints(cluster: Cluster, profileName?: string) {
    const result = new Map<string, (string | undefined)[]>();

    const resourceProfile = cluster.resourceProfiles?.find(profile => profile.name === profileName);
    if (resourceProfile?.placementConstraints?.length) {
      for (const placementConstraint of resourceProfile.placementConstraints) {
        let values = result.get(placementConstraint.name);
        if (!values) { 
          values = [];
          result.set(placementConstraint.name, values);
        }

        if (typeof placementConstraint.value === 'string' && !values.includes(placementConstraint.value)) {
          values.push(placementConstraint.value);
        }
      }
    }

    // add any placement constraints from the cluster that aren't in the profile
    for (const placementConstraint of cluster.placementConstraints || []) {
      let values = result.get(placementConstraint.name);
      if (!values) { 
        values = [];
        result.set(placementConstraint.name, values);
      }

      if (typeof placementConstraint.value === 'string' && !values.includes(placementConstraint.value)) {
        values.push(placementConstraint.value);
      }
    }

    return result;
  }

  updateSessionPrereqs(updates: Record<string, boolean>) {
    this.sessionPrereqs = { ...this.sessionPrereqs, ...updates };
    this.fire('can-start', this.canStartSession());
  }

  async getInfo() {
    
    const response = await fetch(`${this.rpcUrlPrefix}job_launcher_rpc/get_info`, {
      method: 'POST',
      headers: {
        'Content-type': 'application/json',
        ...(this.csrfToken && { 'X-RS-CSRF-Token': this.csrfToken })
      },
      body: JSON.stringify({ method: 'get_info' })
    });

    handle401(response);

    try {
      const result = await response.json() as InfoResult;

      this.info = this.postProcessInfo(result);
      return result;
    } catch (err) {
      console.error(err);
      this.fire('error', err as Error);
    }
    
  } 

  postProcessInfo(info: InfoResult) {
    const adjustLimit = (resourceLimit: ResourceLimit) => {
      const units = resourceUnits(resourceLimit.type);
      if (!units) { return; }
      if (typeof resourceLimit.maxValue === 'string' && resourceLimit.maxValue) {
        resourceLimit.maxValue = formatNumber(resourceLimit.maxValue, units);
      }
      if (typeof resourceLimit.value === 'string' && resourceLimit.value) {
        resourceLimit.value = formatNumber(resourceLimit.value, units);
      }
      if (typeof resourceLimit.defaultValue === 'string' && resourceLimit.defaultValue) {
        resourceLimit.defaultValue = formatNumber(resourceLimit.defaultValue, units);
      }
    };

    for (const cluster of info.clusters) {
      for (const resourceLimit of cluster.resourceLimits || []) {
        adjustLimit(resourceLimit);
      }
      for (const placementConstraint of cluster.placementConstraints || []) {
        // highly cursed name trimming
        placementConstraint.name = placementConstraint.name.trim();
      }
      for (const resourceProfile of cluster.resourceProfiles || []) {
        if (resourceProfile.displayName === resourceProfile.name) { 
          resourceProfile.displayName = prettifyName(resourceProfile.name);
        }
        if (!resourceProfile.limits) { continue; }
        for (const resourceLimit of resourceProfile.limits) {
          adjustLimit(resourceLimit);
        }

        resourceProfile.valid = this.validateProfile(cluster, resourceProfile);
      }
    }
    
    return info;
  }

  prepareLaunchSpec(spec: LaunchSpec) {
    const result = structuredClone(spec);
    for (const [ index, resourceLimit ] of result.resource_limits.entries()) {
      if (!resourceLimit.value) { continue; }
      const units = resourceUnits(resourceLimit.type);
      if (!units) { continue; }
      result.resource_limits[index] = { ...resourceLimit, value: unFormatNumber(resourceLimit.value, units) };
    }

    result.placement_constraints = result.placement_constraints.filter(constraint => constraint.value);

    // final cleanup in case something strange happened
    if (!this.aws.canUse(result.aws_role)) { delete result.aws_role; }
    if (!this.databricks.canUse(result.databricks_instance)) { delete result.databricks_instance; }
    if (!this.snowflake.canUse(this.snowflake.getSnowflakeCredUid(result.snowflake_account, result.snowflake_role))) { 
      delete result.snowflake_account;
      delete result.snowflake_role; 
    }
    
    return result;
  }

  async updateSessionLaunchParams(spec: LaunchSpec) {

    // it only makes sense to do this on resuming sessions
    if (!this.session?.id) { return; }

    const response = await fetch('update_session_launch_params', {
      method: 'POST',
      headers: {
        'Content-type': 'application/json',
        ...(this.csrfToken && { 'X-RS-CSRF-Token': this.csrfToken })
      },
      body: JSON.stringify({
        session_id: this.session?.id,
        launch_parameters: spec
      })
    });

    handle401(response);

    try {
      const code = response.status;
      if (code !== 200) {
        throw new Error(`Failed to update session launch parameters for session ${this.session?.id}`);
      }

    } catch (err) {
      console.error(err);
      this.fire('error', err as Error);
    }
  }

  async launchSession() {

    if (!this.canStartSession()) { return; }

    const spec = this.prepareLaunchSpec(this.spec);

    await this.updateSessionLaunchParams(spec);

    if (!this.homepageClient) { return; }
    const model = this.homepageClient.getDisplayModel()?.model;
    if (!model) { return; }

    let projectId = model.empty_project_id; 
    let workingDir = '~';
    let workspace = null;
    if (this.project) {
      projectId = this.project.id;
      workingDir = this.project.path;
      workspace = this.project.workspace;
    }

    if (typeof this.spec.aws_role === 'string') {
      this.aws.setDefaultCredential(this.spec.aws_role);
    }
    if (typeof this.spec.databricks_instance === 'string') {
      this.databricks.setDefaultCredential(this.spec.databricks_instance);
    }
    if (typeof this.spec.snowflake_account === 'string' && typeof this.spec.snowflake_role === 'string') {
      this.snowflake.setDefaultCredential(JSON.stringify({ defaultAccountId: this.spec.snowflake_account, defaultRole: this.spec.snowflake_role }));
    }

    if (spec.container_image) {
      this.setLastUsedImage(this.spec.cluster, this.spec.container_image);
    }

    try {
      const session = this.session ? {
        project_id: projectId,
        name: this.spec.name,
        ...this.session,
        when: Date.now()
      } : await this.homepageClient.newSessionUrl({
        launch_parameters: spec,
        workbench: this.workbench,
        project_id: projectId,
        working_directory: workingDir,
        workspace: workspace
      }, () => { /* do nothing */ });

      if (!session.when) { session.when = Date.now(); }

      await this.homepageClient.launchSession(session, spec, model.systemUsername, this.workbench, true);
    } catch (err) {
      console.error(err);
    }
  }

  validateLaunchSpec(spec = this.spec) {
    const cluster = this.getCluster();
    if (!cluster) { return [ 'a cluster must be specified' ]; }
    const profile = this.getProfile();

    const allLimits = [ ...cluster.resourceLimits || [], ...profile?.limits || [] ];

    const errors: [string, string][] = [];
    for (const limit of spec.resource_limits) {

      const clusterLimit = allLimits.find(lim => lim.type === limit.type);
      if (profile?.name !== 'custom') {
        if (!clusterLimit) {
          errors.push([ limit.type, 'additional limit has been added which is not in the cluster spec' ]);
        }
      }

      const units = resourceUnits(limit.type);
      const error = validateInput(limit.type, limit.value, limit.maxValue || clusterLimit?.maxValue, units);
      if (!error) { continue; }
      errors.push([ limit.type, error ]);
    }

    if (this.spec.placement_constraints.length) {
      const allPlacementConstraints = this.getPlacementConstraints(cluster, spec.resource_profile);
      for (const constraint of spec.placement_constraints) {
        if (!allPlacementConstraints.has(constraint.name)) {
          errors.push([ constraint.name, 'additional placement constraint has been added which is not in the cluster spec' ]);
          continue;
        }
      }
    }

    if (cluster.supportsContainers && !this.spec.container_image) {
      errors.push([ 'container image', 'a container image must be specified for cluster "${cluster.name}"' ]);
    }

    return errors;
    
  }

  public getLastUsedImages(): Record<string, string> {
    return this.lastUsedImages;
  }

  public setLastUsedImage(cluster: string, image: string) {
    this.lastUsedImages[cluster] = image;
    window.localStorage.setItem(LAST_USED_IMAGES, JSON.stringify(this.lastUsedImages));
  }

}
