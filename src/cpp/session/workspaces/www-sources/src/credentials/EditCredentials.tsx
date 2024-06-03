import React, { useCallback, useContext, useState } from 'react';
import Modal, { IModalProps } from '../comps/Modal';
import LauncherClient  from '../launcher/LauncherClient';
import { LauncherContext } from '../launcher/LauncherProvider';
import { AwsControl } from './AwsControl';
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

  return (
    <Modal { ...modalProps }>
      <LauncherContext.Provider value={ launcherClient }>
        <div className="launcher-ui">
          <AwsControl
            show
            aws={ launcherClient.aws }
          />
          <DatabricksControl 
            show
            databricks={ launcherClient.databricks }
          />
          <SnowflakeControl
            show
            snowflake={ launcherClient.snowflake }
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
