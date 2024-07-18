import React, { useMemo } from 'react';
import { useEffect, useState } from 'react';
import { Databricks } from './Databricks';
import { DatabricksInstance } from '../launcher/LauncherModel';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';
import { Errors } from '../comps/Errors';

import './Credentials.css';
import logoUrl from '../images/databricks_logo.svg';

export interface DatabricksControlProps {
  databricks?: Databricks
  select?: boolean
  canUse?: boolean
}

export function DatabricksControl({ 
  databricks: propDatabricks,
  ...props
}: DatabricksControlProps) {

  const id = 'rstudio_label_databricks_workspace';

  const [ databricks ] = useState(propDatabricks || new Databricks());

  const [ instances, setInstances ] = useState(
    databricks.credentials.filter(instance => props.canUse ? databricks.canUse(instance.url) : true)
  );
  const [ instanceUrl, setInstanceUrl ] = useState(databricks.activeCredential ?? (databricks.getDefaultCredential() || ''));

  const [ pending, setPending ] = useState(databricks.pending(instanceUrl));
  const [ error, setError ] = useState('');

  const authenticated = useMemo(() => {
    const instance = instances.find(instance => instance.url === instanceUrl);
    if (!instance) { return false; }
    return instance.authenticated;
  }, [ instances, instanceUrl ]);

  useEffect(() => {
    const onSignInEvent = () => {
      setPending(databricks.pending(instanceUrl));
    };

    const onSetActive = (id?: string) => {
      setInstanceUrl(id || '');
      setPending(databricks.pending(id));
    };

    setPending(databricks.pending(instanceUrl));

    databricks.on('start-sign-in', onSignInEvent);
    databricks.on('end-sign-in', onSignInEvent);
    databricks.on('set-active-credential', onSetActive);

    return () => {
      databricks.off('start-sign-in', onSignInEvent);
      databricks.off('end-sign-in', onSignInEvent);
      databricks.off('set-active-credential', onSetActive);
    };
  }, [ databricks, instanceUrl ]);

  useEffect(() => {
    const onError = (error: string) => {
      setError(error);
    };

    const onCredentials = (instances: DatabricksInstance[]) => {
      setInstances(instances.filter(instance => props.canUse ? databricks.canUse(instance.url) : true));
      setInstanceUrl(url => url ?? (databricks.getDefaultCredential() || ''));
    };

    databricks.on('credentials', onCredentials);
    databricks.on('error', onError);

    return () => {
      databricks.off('credentials', onCredentials);
      databricks.off('error', onError);
    };
  }, [ databricks, props.canUse ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    setError('');
    const url = evt.currentTarget.value;
    databricks.setActiveCredential(url);
  };

  const onClick = () => {
    if (pending) { return; }

    if (authenticated) {
      databricks.signOut(instanceUrl);
      return;
    }

    setError('');
    databricks.signIn(instanceUrl);
  };

  const onCancel = () => {
    setError('');
    databricks.cancelSignIn(instanceUrl);
  };

  const select = (
    <Select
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
    </Select>
  );

  if (props.select) { return select; }

  return (
    <div
      className={ `resource-limit credential-control ${!instances.length ? 'disabled' : ''}` }
      id="rstudio_group_databricks_workspace"
      { ...!instances.length && { inert: 'true' } }
    >
      <label htmlFor={ id }>Databricks Workspace</label>
      <DatabricksLogo/>
      { select }
      <div className="credential-actions">
        <button 
          data-action="sign-in"
          className={ `btn ${(instanceUrl && !pending && !authenticated) ? 'btn-primary' : 'btn-secondary'}` }
          disabled={ !(instanceUrl && !pending) }
          style={ { pointerEvents: undefined } }
          onClick={ onClick }
        >
          { authenticated ? 'Sign Out' : (error ? 'Retry' : (pending ? 'Signing In...' : 'Sign In')) }
        </button>
        <Show when={ pending }>
          <button 
            title="Cancel sign-in" 
            data-action="cancel-sign-in"
            style={ {
              color: 'var(--red)',
              borderColor: 'var(--red)',
              minWidth: 0
            } }
            className="btn btn-secondary" 
            onClick={ onCancel }
          >
            &#10005;
          </button>
        </Show>
      </div>
      <Show when={ error }>
        <Errors error={ error }/>
      </Show>
      <Show when={ !instances.length }>
        <div className="decoration">Databricks workspaces are not configured</div>
      </Show>
    </div>
  );
}

export const DatabricksLogo = ({ grey }: { grey?: boolean }) => (
  <svg 
    style={ { filter: grey ? 'saturate(0)' : undefined } } 
    className="vendor-logo" 
    viewBox="0 0 22 22"
    aria-hidden="true"
  >
    <use href={ `${logoUrl}#logo` }/>
  </svg>
);
