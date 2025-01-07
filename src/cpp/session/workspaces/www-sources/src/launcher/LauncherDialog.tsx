import React, { useState, useEffect, useMemo, useCallback } from 'react';
import WorkbenchSelection from './WorkbenchSelection';
import LauncherClient, { Session } from './LauncherClient';
import { LaunchSpec } from './LauncherModel';
import { Positron, RStudio, VSCode, Workbenches } from '../client/Workbenches';
import HomepageClient from '../client/HomepageClient';
import Modal, { IModalProps } from '../comps/Modal';
import { IRecentProject } from '../client/Interface';
import { LauncherContext } from './LauncherProvider';
import { ClusterList } from './ClusterList';
import { ClusterOptions } from './ClusterOptions';
import { WorkbenchError } from './WorkbenchError';
import { Show } from '../comps/Show';
import { Credential } from '../credentials/Credential';
import { EditCredentialsButton } from '../credentials/EditCredentials';
import { CredentialSelection } from '../credentials/CredentialSelection';
import { DEVELOPMENT } from '../dev_switch';

import './LauncherDialog.css';
import './LaunchModal.css';

export interface LauncherDialogProps extends IModalProps {
  remote: HomepageClient
  project?: IRecentProject
  launcherClient?: LauncherClient
  defaultNames?: string[]
  workbenches?: string[]
  workbench?: string
  session?: Session
}

export function LauncherDialog({ 
  remote,
  project,
  launcherClient: propLauncherClient,
  workbenches: propWorkbenches,
  workbench: propWorkbench,
  defaultNames,
  session,
  ...modalProps 
}: LauncherDialogProps) {

  const [ launcherClient ] = useState(propLauncherClient || new LauncherClient({ homepageClient: remote }));

  const [ workbenches, setWorkbenches ] = useState<string[]>(propWorkbenches || launcherClient.workbenches || []);
  const [ canStart, setCanStart ] = useState(true);

  const [ autoJoin, setAutoJoin ] = useState(false);
  const [ notify, setNotify ] = useState(false);

  const [ disableNotifications, setDisableNotifications ] = useState(typeof Notification === 'undefined' || Notification.permission === 'denied');

  const [ workbench, setWorkbench ] = useState<typeof Workbenches[number] | undefined>(launcherClient.workbench);
  const [ spec, setSpec ] = useState(session?.launch_parameters || { ...launcherClient.spec });

  const [ fatal, setFatal ] = useState('');

  const providers = useMemo(() => [ launcherClient.aws, launcherClient.databricks, launcherClient.snowflake ] as Credential[], [ launcherClient ]);
  const [ showProviders, setShowProviders ] = useState(providers.some(provider => !!provider.credentials.length)); 

  useEffect(() => {
    if (!propWorkbenches?.length || !workbench) { return; }
    if (!propWorkbenches.includes(workbench)) {
      setWorkbench(propWorkbenches.at(0));
    }
  }, [ workbench, propWorkbenches ]);

  useEffect(() => {
    const onSpecUpdated = (spec: LaunchSpec) => {
      setSpec({ ...spec });
      setFatal('');
    };

    const onInfoUpdated = () => {
      if (!launcherClient.workbenches?.length) { return; }
      setWorkbenches(launcherClient.workbenches);
      setFatal('');
    };

    const onSetWorkbench = (workbench: typeof Workbenches[number]) => {
      setWorkbench(workbench);
      setFatal('');
    };

    const onSetProject = () => {
      setWorkbench(undefined);
    };

    const onCanStart = (canStart: boolean) => {
      setCanStart(canStart);
    };

    const onFatal = (err: string) => {
      setFatal(err);
    };

    setSpec(launcherClient.spec);
    setCanStart(launcherClient.canStartSession());

    launcherClient.on('spec-updated', onSpecUpdated);
    launcherClient.on('info-updated', onInfoUpdated);
    launcherClient.on('set-workbench', onSetWorkbench);
    launcherClient.on('set-project', onSetProject);
    launcherClient.on('can-start', onCanStart);
    launcherClient.on('fatal', onFatal);

    if (!!DEVELOPMENT) {
      window.launcher = launcherClient;
    }

    return () => {
      launcherClient.off('spec-updated', onSpecUpdated);
      launcherClient.off('info-updated', onInfoUpdated);
      launcherClient.off('set-workbench', onSetWorkbench);
      launcherClient.off('set-project', onSetProject);
      launcherClient.off('can-start', onCanStart);
      launcherClient.off('fatal', onFatal);
    };
  }, [ launcherClient ]);

  useEffect(() => {
    const onCredentials = () => setShowProviders(providers.some(provider => !!provider.credentials.length));

    for (const provider of providers) { 
      provider.on('credentials', onCredentials); 
    }

    return () => {
      for (const provider of providers) {
        provider.off('credentials', onCredentials); 
      }
    };
  }, [ launcherClient, providers ]);

  useEffect(() => {
    const onSetAutoJoin = (autoJoin: boolean) => {
      setAutoJoin(autoJoin);
    };

    const onSetNotify = (notify: boolean) => {
      setNotify(notify);
    };

    setAutoJoin(remote.getAutoJoin());
    setNotify(remote.getNotifyByDefault());

    remote.on('set-auto-join', onSetAutoJoin);
    remote.on('set-notify', onSetNotify);
    return () => {
      remote.off('set-auto-join', onSetAutoJoin);
      remote.off('set-notify', onSetNotify);
    };
  }, [ remote ]);

  useEffect(() => {
    launcherClient.init({
      project,
      workbench: propWorkbench,
      workbenches: propWorkbenches,
      defaultNames,
      session: session
    });
  }, [ defaultNames, launcherClient, project, propWorkbenches, propWorkbench, session ]);

  const onSelectActiveWorkbench = (workbench: string) => {
    launcherClient.setWorkbench(workbench);
  };

  const onSetNotify = useCallback(async(value: boolean, permission?: string) => {
    if (typeof Notification === 'undefined') { return; }

    if (permission === undefined) { permission = Notification.permission; }

    if (value && permission == 'denied') {
      if (notify) {
        // This might occur when permission is granted but later revoked.
        setNotify(false);
        remote.setNotifyByDefault(false);
      }
      setDisableNotifications(true);
      return;
    }

    if (permission == 'granted') {
      setNotify(value);
      remote.setNotifyByDefault(value);
      return;
    }

    const result = await Notification.requestPermission();
    onSetNotify(value, result);
  }, [ notify, remote ]);

  const onDismiss = async (accepted: boolean, checked: boolean, input: string, escaped: boolean) => {
    if (accepted) {
      launcherClient.launchSession();
    }
    modalProps.onDismiss?.(accepted, checked, input, escaped);
  };

  return (
    <Modal 
      acceptText='Start Session'
      cancelText='Cancel'
      cancellable
      { ...modalProps }
      disableDismiss={ !canStart }
      onDismiss={ onDismiss }
      actions={ 
        <>
          <div 
            id="modal-auto-join-button"
            title="If enabled, the page will be automatically navigated to join the session when it is ready."
            className={ `auto-join${ autoJoin ? ' checked' : ''}${canStart ? '' : ' disabled'}` }
            onClick={ () => { remote.setAutoJoin(!autoJoin); } }
          >
            <input 
              type="checkbox" 
              role="checkbox" 
              aria-labelledby="autojoin-label"
              aria-disabled={ !canStart }
              checked={ autoJoin }
              onChange={ evt => { remote.setAutoJoin(evt.currentTarget.checked); } }
              disabled={ !canStart }
            />
            <span id="autojoin-label" style={ { zIndex: 100, display: 'inline-block' } }>Join session when ready</span>
          </div>
          { !disableNotifications && <div
            id="modal-notification-button"
            title="When enabled, the page will send a notification when the session is ready."
            className={ `auto-join${ notify ? ' checked' : ''}${ canStart ? '' : ' disabled'}` }
            onClick={ () => { onSetNotify(!notify); } }
          >
            <input
              type="checkbox"
              role="checkbox"
              aria-label="enable notifications"
              aria-disabled={ !canStart }
              checked={ notify }
              onChange={ evt => { remote.setNotifyByDefault(evt.currentTarget.checked); } }
              disabled={ !canStart }
            />
            <span style={ { zIndex: 100, display: 'inline-block' } }>Notify when ready</span>
          </div> }
          <div style={ { flex: 1 } }/>
        </>
      }
    >
      <LauncherContext.Provider value={ launcherClient }>
        <div className="launcher-ui">
          <WorkbenchSelection 
            onSelectActiveWorkbench={ onSelectActiveWorkbench } 
            workbenches={ workbenches }
            activeWorkbench={ workbench } 
          />
          <WorkbenchError>
            <Show when={ workbench }>
              <label htmlFor="rstudio_label_session_name">Session Name</label>
              <input 
                id="rstudio_label_session_name"
                value={ spec.name }
                onChange={ evt => { launcherClient.setName(evt.currentTarget.value); } }
              />
              <Show when={ showProviders && [ VSCode, RStudio, Positron ].includes(workbench || '') }>
                <fieldset style={ { position: 'relative' } } id="rstudio_label_session_credentials">
                  <legend className="options">Session Credentials</legend>
                  <EditCredentialsButton 
                    style={ { position: 'absolute', top: '-0.33rem', right: 0 } }
                    className="btn btn-default"
                    launcherClient={ launcherClient }
                  />
                  <CredentialSelection launcherClient={ launcherClient } style={ { marginTop: '0.5rem' } }/>
                </fieldset>
              </Show>
              <ClusterList/>
              <ClusterOptions clusterName={ spec.cluster }/>
              <Show when={ fatal }>
                <div id="launcher-fatal-configuration" style={ { color: 'var(--red)', marginTop: '0.5em' } }>
                  { fatal }
                </div>
              </Show>
            </Show>
          </WorkbenchError>
        </div>
      </LauncherContext.Provider>
    </Modal>
  );

}
