import React, { useContext, useEffect, useMemo, useState } from 'react';
import { Cluster, InfoResult, LaunchSpec } from './LauncherModel';
import { ResourceLimitField } from './ResourceLimit';
import { PlacementConstraintField } from './PlacementConstraint';
import { ImageSelection } from './ImageSelection';
import { QueueSelection } from './QueueSelection';
import { LauncherContext } from './LauncherProvider';
import { Show } from '../comps/Show';
import { idName } from './LauncherClient';
import { Select } from '../comps/Select';
import { Positron, VSCode } from '../client/Workbenches';

export interface ClusterOptionsProps {
  clusterName: string
}

export function ClusterOptions({ clusterName }: ClusterOptionsProps) {

  const launcherClient = useContext(LauncherContext);

  const [ cluster, setCluster ] = useState<Cluster | undefined>((launcherClient.info?.clusters || []).find(cluster => cluster.name === clusterName));
  const [ workbench, setWorkbench ] = useState<string | undefined>(launcherClient.workbench);
  const [ isCustom, setIsCustom ] = useState(false);
  const [ profileName, setProfileName ] = useState('');

  const profile = useMemo(() => {
    const result = launcherClient.getProfile(profileName);
    return result;
  }, [ launcherClient, profileName ]);

  const hasOptions = useMemo(() => {
    if (!cluster) { return false; }
    if (!launcherClient.getAvailableClusters().map(cluster => cluster.name).includes(cluster.name)) { return false; }
    return cluster.resourceLimits?.length || cluster.placementConstraints?.length;
  }, [ cluster, launcherClient ]);

  const profileSelectionVisible = useMemo(() => {
    if (!cluster) { return false; }
    if (!cluster.resourceProfiles?.length) { return false; }
    if (cluster.resourceProfiles.length === 1 && 
        cluster.resourceProfiles[0].name === 'custom') { return false; }        
    return true;
  }, [ cluster ]);

  const placementConstraints = useMemo<[ string, (string | undefined)[] ][]>(() => {
    if (!cluster) { return []; }
    const result = Array.from(launcherClient.getPlacementConstraints(cluster, profileName).entries());
    return result;
  }, [ cluster, launcherClient, profileName ]);

  const showQueues = useMemo(() => {
    if (!cluster) { return false; }
    return !!cluster.queues?.length;
  }, [ cluster ]);
  
  const showImage = useMemo(() => {
    if (!cluster) { return false; }
    const availableImages = launcherClient.getAvailableImages(cluster);
    return (cluster.supportsContainers &&
        (availableImages.length || cluster.allowUnknownImages || cluster.defaultImage));
  }, [ cluster, launcherClient ]);

  useEffect(() => {
    if (!cluster) {
      setIsCustom(true);
      return;
    }
    setIsCustom(!profileSelectionVisible || profileName === 'custom');
  }, [ cluster, profileName, profileSelectionVisible ]);

  useEffect(() => {
    const onInfoUpdated = (info: InfoResult) => {
      setCluster(info.clusters.find(cluster => cluster.name === clusterName));
    };

    launcherClient.on('info-updated', onInfoUpdated);

    if (launcherClient.info) { onInfoUpdated(launcherClient.info); }

    return () => {
      launcherClient.off('info-updated', onInfoUpdated);
    };
  }, [ launcherClient, clusterName ]);

  useEffect(() => {
    const onSpecUpdated = (spec: Partial<LaunchSpec>) => {
      if (typeof spec.resource_profile === 'string') {
        setProfileName(spec.resource_profile);
      }
    };

    const onSetWorkbench = (workbench: string) => {
      setWorkbench(workbench);
    };

    launcherClient.on('spec-updated', onSpecUpdated);
    launcherClient.on('set-workbench', onSetWorkbench);

    if (launcherClient.spec) { onSpecUpdated(launcherClient.spec); }

    return () => {
      launcherClient.off('spec-updated', onSpecUpdated);
      launcherClient.off('set-workbench', onSetWorkbench);
    };
  }, [ launcherClient ]);

  return (!cluster || !hasOptions) ? null : (
    <fieldset id="rstudio_label_cluster_options">
      <legend className="options">Cluster Options</legend>
      <Show when={ (workbench === Positron || workbench == VSCode) && cluster.resourceLimits?.length }>
        <div style={ { marginTop: '2rem', marginBottom: '0.2rem', color: 'color-mix(in srgb, var(--black) 30%, var(--gold))' } }>
          When selecting a memory amount, use at least 4 GB
        </div>
      </Show>
      <div className="fields">
        <Show when={ profileSelectionVisible }>
          <div className="resource-limit full-width">
            <label htmlFor="rstudio_label_resource_profile">Resource Profile</label>
            <Select 
              id="rstudio_label_resource_profile"
              onInput={ evt => { launcherClient.setProfile(evt.currentTarget.value); } }
              value={ profileName }
            >
              { (cluster.resourceProfiles || []).map(profile => (
                <option 
                  disabled={ !(profile.valid ?? true) }
                  key={ profile.name } 
                  value={ profile.name }
                >
                  { profile.displayName || profile.name }
                </option>
              )) }
            </Select>
          </div>
        </Show>
        { 
          cluster.resourceLimits?.map(limit =>
            <Show 
              key={ limit.type } 
              when={ ![ 'CPU Request', 'Memory Request' ].includes(limit.type) }
            >
              <div className="resource-limit" id={ `rstudio_group_${idName(limit.type)}` }>
                <ResourceLimitField 
                  { ...limit } 
                  { ...launcherClient.getResourceLimit(limit.type) } 
                  disabled={ !isCustom }
                />
              </div>
            </Show>
          )
        }
        <Show when={ cluster.placementConstraints?.length }>
          { placementConstraints.map(([ name, values ]) =>
            <div key={ name } className="resource-limit" id={ `rstudio_group_${idName(name)}` }>
              <PlacementConstraintField 
                { ...launcherClient.getPlacementConstraint(name) } 
                name={ name } 
                values={ values } 
                disabled={ !isCustom && !!profile?.placementConstraints?.find(pc => pc.name === name) } 
              />
            </div>
          ) } 
        </Show>
        <Show when={ showQueues }>
          <div className="resource-limit full-width" id="rstudio_group_queue">
            <QueueSelection
              queue={ launcherClient.spec.queues[0] }
              defaultQueue={ cluster.defaultQueue }
              queues={ cluster.queues }
              disabled={ !isCustom && !!profile?.queue }
            />
          </div>
        </Show>
        <Show when={ showImage }>
          <div className="resource-limit full-width" id="rstudio_group_image">
            <ImageSelection cluster={ cluster } />
          </div>
        </Show>
      </div>
    </fieldset>

  );
}
