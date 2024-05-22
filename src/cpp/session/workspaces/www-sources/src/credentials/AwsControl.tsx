import React from 'react';
import { AWS } from './AWS';
import { useEffect, useState } from 'react';

import './Credentials.css';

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
      <div className="resource-limit credential-control" id="rstudio_group_aws_role">
        <label htmlFor={ id }>AWS Role</label> 
        <div className="flex center" style={ { gap: '4px' } }>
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
        </div>
        { !!error &&
          <div className="decoration error">
            { error }
          </div>
        }
      </div>
    );
}
