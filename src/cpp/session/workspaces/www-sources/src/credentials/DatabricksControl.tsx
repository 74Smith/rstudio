import React, { useMemo } from 'react';
import { useEffect, useState } from 'react';
import { Databricks } from './Databricks';
import { DatabricksInstance } from '../launcher/LauncherModel';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';

import './Credentials.css';

export interface DatabricksControlProps {
  instanceUrl?: string
  databricks?: Databricks
  show?: boolean
  onChange: (url: string, authenticated: boolean) => void
}

export function DatabricksControl({ 
  instanceUrl: propInstanceUrl,
  databricks: propDatabricks,
  show,
  onChange 
}: DatabricksControlProps) {

  const id = 'rstudio_label_databricks_workspace';

  const [ databricks ] = useState(propDatabricks || new Databricks());

  const [ instances, setInstances ] = useState([ ...databricks.credentials ]);
  const [ instanceUrl, setInstanceUrl ] = useState(propInstanceUrl ?? (databricks.getDefaultCredential() || ''));

  const [ pending, setPending ] = useState(databricks.pendingSignIns.has(instanceUrl));
  const [ error, setError ] = useState('');

  const authenticated = useMemo(() => {
    const instance = instances.find(instance => instance.url === instanceUrl);
    if (!instance) { return false; }
    return instance.authenticated;
  }, [ instances, instanceUrl ]);

  useEffect(() => {
    if (!instances.length) { return; }
    const instance = instances.find(instance => instance.url === instanceUrl);
    if (!instance) { return; }
    onChange(instanceUrl, instance.authenticated);
  }, [ instances, instanceUrl, onChange ]);

  useEffect(() => {
    setPending(databricks.pendingSignIns.has(instanceUrl));
  }, [ instanceUrl, databricks ]);

  useEffect(() => {
    if (typeof propInstanceUrl === 'undefined') { return; }
    setInstanceUrl(propInstanceUrl);
  }, [ propInstanceUrl ]);

  useEffect(() => {
    const onEndSignIn = (instance: DatabricksInstance, authenticated?: boolean) => {
      setPending(databricks.pendingSignIns.has(instanceUrl));
      if (typeof authenticated === 'undefined') { return; }
      onChange(instance.url, authenticated);
    };

    databricks.on('end-sign-in', onEndSignIn);

    return () => {
      databricks.off('end-sign-in', onEndSignIn);
    };
  }, [ databricks, instanceUrl, onChange ]);

  useEffect(() => {
    const onError = (error: string) => {
      setError(error);
    };

    const onCredentials = (instances: DatabricksInstance[]) => {
      setInstances([ ...instances ]);
    };

    databricks.on('credentials', onCredentials);
    databricks.on('error', onError);

    databricks.init();

    return () => {
      databricks.off('credentials', onCredentials);
      databricks.off('error', onError);
    };
  }, [ databricks ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    setError('');
    const url = evt.currentTarget.value;
    if (!url) {
      onChange(url, true);
      return;
    }

    const instance = instances.find(instance => instance.url === url);
    if (!instance) { return; }
    onChange(url, instance.authenticated);
  };

  const onClick = () => {
    if (pending || authenticated) { return; }

    setError('');
    setPending(true);
    databricks.signIn(instanceUrl);
  };

  return (!instances.length && !show) ? null :
    (
      <div className="resource-limit credential-control" id="rstudio_group_databricks_workspace">
        <label htmlFor={ id }>Databricks Workspace</label> 
        <div className="flex center" style={ { gap: '4px' } }>
          <select
            id={ id }
            value={ instanceUrl }
            onInput={ onInput }
            style={ { flex: 1 } }
          >
            { instances.map(instance => 
              <option key={ instance.url } value={ instance.url }>
                { `${prettifyName(instance.display_name || instance.name)} (${instance.url})` }
              </option>
            ) }
            <option value="">None</option>
          </select>
          <button 
            className={ `btn ${(instanceUrl && !pending) ? 'btn-primary' : 'btn-secondary'}` }
            disabled={ !instanceUrl || pending }
            style={ { pointerEvents: authenticated ? 'none' : undefined } }
            onClick={ onClick }
          >
            { authenticated ? 'Signed In' : (error ? 'Retry' : (pending ? 'Signing in...' : 'Sign In')) }
          </button>
        </div>
        <Show when={ error }>
          <div className="decoration error">
            { error }
          </div>
        </Show>
      </div>
    );
}
