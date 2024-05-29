import React from 'react';
import { AWS } from './AWS';
import { useEffect, useState } from 'react';
import { Show } from '../comps/Show';

import './Credentials.css';
import logoUrl from '../images/aws_logo.svg';

export interface AwsControlProps {
  aws?: AWS
  show?: boolean
  select?: boolean
  icon?: boolean
}

export function AwsControl({ 
  aws: propAws,
  show,
  ...props
}: AwsControlProps) {

  const id = 'rstudio_label_aws_role';

  const [ aws ] = useState(propAws || new AWS());

  const [ roles, setRoles ] = useState([ ...aws.credentials ]);
  const [ role, setRole ] = useState(aws.activeCredential ?? (aws.getDefaultCredential() || ''));

  const [ error, setError ] = useState('');

  useEffect(() => {
    const onError = (error: string) => {
      setError(error);
    };

    const onCredentials = (roles: string[]) => {
      setRoles([ ...roles ]);
    };

    const onSetActive = (role?: string) => {
      setRole(role || '');
    };

    aws.on('credentials', onCredentials);
    aws.on('error', onError);
    aws.on('set-active-credential', onSetActive);

    aws.init();

    return () => {
      aws.off('credentials', onCredentials);
      aws.off('error', onError);
      aws.off('set-active-credential', onSetActive);
    };
  }, [ aws ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    setError('');
    const role = evt.currentTarget.value;
    aws.setActiveCredential(role);
    return;
  };

  const select = (
    <select
      id={ id }
      value={ role }
      onInput={ onInput }
    >
      { roles.map(role => 
        <option key={ role } value={ role }>
          { role }
        </option>
      ) }
      <option value="">None</option>
    </select>
  );

  if (props.select) { return select; }

  return (!roles.length && !show) ? null :
    (
      <div 
        className={ `resource-limit credential-control ${!roles.length ? 'disabled': ''}` } 
        id="rstudio_group_aws_role"
        { ...!roles.length && { inert: 'true' } }
      >
        <label htmlFor={ id }>AWS Role</label> 
        <AwsLogo/>
        { select }
        <Show when={ error }>
          <div className="decoration error">
            { error }
          </div>
        </Show>
      </div>
    );
}

export const AwsLogo = () => (
  <svg className="vendor-logo" viewBox="0 0 304 182">
    <use href={ `${logoUrl}#text` } style={ { fill: 'var(--black)' } }/>
    <use href={ `${logoUrl}#smile` } style={ { fill: '#FF9900' } }/>
  </svg>
);
