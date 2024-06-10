import React, { useContext, useEffect, useState } from 'react';
import { Workbenches } from '../client/Workbenches';
import { LaunchSpec } from './LauncherModel';
import { LauncherContext } from './LauncherProvider';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';

export function ClusterList() {

  const launcherClient = useContext(LauncherContext);

  const [ clusters, setClusters ] = useState(launcherClient.getAvailableClusters());
  const [ cluster, setCluster ] = useState(launcherClient.spec.cluster);

  useEffect(() => {
    const onSpecUpdated = (spec: LaunchSpec) => {
      setCluster(spec.cluster);
    };

    const onSetWorkbench = (workbench: typeof Workbenches[number]) => {
      setClusters(launcherClient.getAvailableClusters(workbench));
    };

    launcherClient.on('spec-updated', onSpecUpdated);
    launcherClient.on('set-workbench', onSetWorkbench);
    return () => {
      launcherClient.off('spec-updated', onSpecUpdated);
      launcherClient.off('set-workbench', onSetWorkbench);
    };
  }, [ launcherClient ]);

  return (
    <Show when={ clusters.length > 1 }>
      <label htmlFor="rstudio_label_cluster">
        Cluster
      </label>
      <Select 
        id="rstudio_label_cluster"
        value={ cluster }
        onChange={ evt => { launcherClient.setCluster(evt.currentTarget.value); } }
      >
        {
          clusters.map((cluster, index) => (
            <option 
              key={ `${cluster.name}-${index}` } 
              value={ cluster.name }
            >
              { cluster.name } 
            </option>
          ))
        }
      </Select>
    </Show>
  );
}
