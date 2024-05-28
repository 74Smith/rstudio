import React from 'react';
import { AWS } from './AWS';
import { useEffect, useState } from 'react';

import './Credentials.css';
import logoUrl from '../images/Amazon_Web_Services_Logo.svg';

export interface AwsControlProps {
  role?: string
  aws?: AWS
  show?: boolean
  onChange: (role: string) => void
}

export function AwsControl({ 
  role: propRole,
  aws: propAws,
  show,
  onChange 
}: AwsControlProps) {

  const id = 'rstudio_label_aws_role';

  const [ aws ] = useState(propAws || new AWS());

  const [ roles, setRoles ] = useState([ ...aws.credentials ]);
  const [ role, setRole ] = useState(propRole ?? (aws.getDefaultCredential() || ''));

  const [ error, setError ] = useState('');

  useEffect(() => {
    if (typeof propRole === 'undefined') { return; }
    setRole(propRole);
  }, [ propRole ]);

  useEffect(() => {
    const onError = (error: string) => {
      setError(error);
    };

    const onCredentials = (roles: string[]) => {
      setRoles([ ...roles ]);
    };

    aws.on('credentials', onCredentials);
    aws.on('error', onError);

    aws.init();

    return () => {
      aws.off('credentials', onCredentials);
      aws.off('error', onError);
    };
  }, [ aws ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    setError('');
    const role = evt.currentTarget.value;
    onChange(role);
    return;
  };

  return (!roles.length && !show) ? null :
    (
      <div 
        className={ `resource-limit credential-control ${!roles.length ? 'disabled': ''}` } 
        id="rstudio_group_aws_role"
        { ...!roles.length && { inert: 'true' } }
      >
        <label htmlFor={ id }>AWS Role</label> 
        <svg className="vendor-logo" viewBox="0 0 304 182">
          <use href={ `${logoUrl}#text` } style={ { fill: 'var(--black)' } }/>
          <use href={ `${logoUrl}#smile` } style={ { fill: '#FF9900' } }/>
        </svg>
        <select
          id={ id }
          value={ role }
          onInput={ onInput }
          style={ { flex: 1 } }
        >
          { roles.map(role => 
            <option key={ role } value={ role }>
              { role }
            </option>
          ) }
          <option value="">None</option>
        </select>
        { !!error &&
          <div className="decoration error">
            { error }
          </div>
        }
      </div>
    );
}
