import React from 'react';
import { AWS } from './AWS';
import { useEffect, useState } from 'react';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';
import { Errors } from '../comps/Errors';

import './Credentials.css';
import logoUrl from '../images/aws_logo.svg';
import { OAuthControl } from './OAuthControl';

export interface AwsControlProps {
  aws?: AWS
  select?: boolean
  icon?: boolean
}

export function AwsControl({ 
  aws: propAws,
  ...props
}: AwsControlProps) {

  const id = 'rstudio_label_aws_role';

  const [ aws ] = useState(propAws || new AWS());

  const [ roles, setRoles ] = useState([ ...aws.credentials ]);
  const [ role, setRole ] = useState(aws.activeCredential ?? (aws.getDefaultCredential() || ''));

  useEffect(() => {
    const onCredentials = (roles: string[]) => {
      setRoles([ ...roles ]);
    };

    const onSetActive = (role?: string) => {
      setRole(role || '');
    };

    aws.on('credentials', onCredentials);
    aws.on('set-active-credential', onSetActive);

    return () => {
      aws.off('credentials', onCredentials);
      aws.off('set-active-credential', onSetActive);
    };
  }, [ aws ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    const role = evt.currentTarget.value;
    aws.setActiveCredential(role);
    return;
  };

  const select = (
    <Select
      id={ id }
      value={ role }
      onInput={ onInput }
    >
      { roles.map(role => 
        <option key={ role } value={ role }>
          { role }
        </option>
      ) }
    </Select>
  );

  if (props.select) { return select; }

  return null;
}

export const AwsLogo = ({ grey }: { grey?: boolean }) => (
  <svg 
    style={ { filter: grey ? 'saturate(0)' : undefined } } 
    className="vendor-logo" 
    viewBox="0 0 304 182"
    aria-hidden="true"
  >
    <use href={ `${logoUrl}#text` } style={ { fill: 'var(--black)' } }/>
    <use href={ `${logoUrl}#smile` } style={ { fill: '#FF9900' } }/>
  </svg>
);
