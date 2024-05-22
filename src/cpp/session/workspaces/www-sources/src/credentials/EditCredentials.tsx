import React, { useCallback, useContext, useEffect, useState } from 'react';
import Modal, { IModalProps } from '../comps/Modal';
import LauncherClient  from '../launcher/LauncherClient';
import { LauncherContext } from '../launcher/LauncherProvider';
import { AwsControl } from './AwsControl';
import { LaunchSpec } from 'launcher/LauncherModel';
import { DatabricksControl } from './DatabricksControl';
import { SnowflakeControl } from './SnowflakeControl';

export interface EditCredentialsProps extends IModalProps {
  launcherClient?: LauncherClient;
}

export function EditCredentialsDialog({ 
  launcherClient: propClient,
  ...modalProps
}: EditCredentialsProps) {

  const providedLauncherClient = useContext(LauncherContext);

  const [ launcherClient ] = useState(propClient || providedLauncherClient || new LauncherClient({})); 
  const [ spec, setSpec ] = useState(launcherClient.spec);

  useEffect(() => {
    const onUpdateSpec = (spec: LaunchSpec) => {
      setSpec(spec);
    };

    launcherClient.on('spec-updated', onUpdateSpec);
  
    return () => {
      launcherClient.off('spec-updated', onUpdateSpec);
    };
  });

  return (
    <Modal { ...modalProps }>
      <LauncherContext.Provider value={ launcherClient }>
        <div className="launcher-ui">
          <AwsControl
            show
            aws={ launcherClient.aws }
            onChange={ useCallback(role => { 
              launcherClient.updateLaunchSpec({ aws_role: role });
            }, [ launcherClient ]) }
            role={ 'aws_role' in spec ? (spec.aws_role || '') : undefined }
          />
          <DatabricksControl 
            show
            databricks={ launcherClient.databricks }
            onChange={ useCallback((url, authenticated) => { 
              launcherClient.updateSessionPrereqs({ databricks: authenticated }); 
              launcherClient.updateLaunchSpec({ databricks_instance: url });
            }, [ launcherClient ]) }
            instanceUrl={ 'databricks_instance' in spec ? (spec.databricks_instance || '') : undefined }
          />
          <SnowflakeControl
            show
            snowflake={ launcherClient.snowflake }
            onChange={ useCallback((id, role, authenticated) => { 
              launcherClient.updateSessionPrereqs({ snowflake: authenticated }); 
              launcherClient.updateLaunchSpec({ snowflake_account: id, snowflake_role: role });
            }, [ launcherClient ]) }
            accountId={ 'snowflake_account' in spec ? (spec.snowflake_account || '') : undefined }
          />
        </div>
      </LauncherContext.Provider>
    </Modal>
  );

}

export interface EditCredentialsButtonProps extends React.HTMLAttributes<HTMLButtonElement> {
  launcherClient: LauncherClient;
}

export function EditCredentialsButton({ launcherClient: propClient, ...rest }: EditCredentialsButtonProps) {

  const providedLauncherClient = useContext(LauncherContext);

  const [ launcherClient ] = useState(propClient || providedLauncherClient); 

  const [ modalVisible, setModalVisible ] = useState(false);

  const onDismiss = useCallback(() => setModalVisible(false), [ setModalVisible ]);

  return (
    <>
      <button { ...rest } onClick={ () => setModalVisible(true) }>Edit Credentials</button>
      <EditCredentialsDialog 
        launcherClient={ launcherClient } 
        title="Edit Credentials"
        visible={ modalVisible }
        onDismiss={ onDismiss } 
      />
    </>
  );

}
