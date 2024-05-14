import React, { useEffect, useState } from 'react';
import { useLauncher } from './LauncherProivder';
import { Workbenches } from '../client/Workbenches';
import { LaunchSpec } from './launcher_model';

export function ClusterList() {

  const launcherClient = useLauncher();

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

  return !clusters.length ? null : (
    <>
      <label htmlFor="rstudio_label_cluster">
        Cluster
      </label>
      <select 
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
      </select>
    </>
  );
}
