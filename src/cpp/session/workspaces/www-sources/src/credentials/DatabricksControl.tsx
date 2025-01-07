import React from 'react';
import { useEffect, useState } from 'react';
import { Databricks } from './Databricks';
import { DatabricksInstance } from '../launcher/LauncherModel';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';
import { OAuthControl } from './OAuthControl';
import { ProviderSection } from './ProviderSection';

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

  const [ error, setError ] = useState('');

  useEffect(() => {
    const onError = (error: string, credential?: string) => {
      if (credential) { return; }
      setError(error);
    };

    const onCredentials = (instances: DatabricksInstance[]) => {
      setInstances(instances.filter(instance => props.canUse ? databricks.canUse(instance.url) : true));
      setInstanceUrl(url => url ?? (databricks.getDefaultCredential() || ''));
    };

    const onSetActive = (id?: string) => {
      setInstanceUrl(id || '');
    };

    databricks.on('credentials', onCredentials);
    databricks.on('error', onError);
    databricks.on('set-active-credential', onSetActive);

    return () => {
      databricks.off('credentials', onCredentials);
      databricks.off('error', onError);
      databricks.off('set-active-credential', onSetActive);
    };
  }, [ databricks, props.canUse ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    setError('');
    const url = evt.currentTarget.value;
    databricks.setActiveCredential(url);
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
    <Show when={ instances.length }>
      <ProviderSection
        title={ databricks.providerName || 'Databricks' }
        logo={ <DatabricksLogo/> }
        id="rstudio_group_databricks_workspace"
        disabled={ !instances.length }
        error={ error }
        clearError={ () => setError('') }
      >
        <div className="oauth-controls">
          { instances.map(instance => 
            <OAuthControl 
              key={ instance.url } 
              title={ `${prettifyName(instance.display_name || instance.name)} (${instance.url})` } 
              credentialId={ instance.url } 
              provider={ databricks } 
            />
          ) }
        </div>
      </ProviderSection>
    </Show>
  );
}

export const DatabricksLogo = ({ grey, ...rest }: { grey?: boolean } & React.SVGProps<SVGSVGElement>) => (
  <svg 
    style={ { filter: grey ? 'saturate(0)' : undefined } } 
    className="vendor-logo" 
    viewBox="0 0 22 22"
    aria-hidden="true"
    { ...rest }
  >
    <use href={ `${logoUrl}#logo` }/>
  </svg>
);
