import React, { useContext, useEffect, useState } from 'react';
import { idName } from './LauncherClient';
import { LauncherContext } from './LauncherProvider';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';

export interface PlacementConstraintFieldProps {
  name: string
  value?: string
  values: (string | undefined)[]
  disabled?: boolean
}

export function PlacementConstraintField({
  name,
  value: propValue,
  values,
  disabled
}: PlacementConstraintFieldProps) {

  const id = `rstudio_label_${idName(name)}`;

  const launcherClient = useContext(LauncherContext);

  const [ value, setValue ] = useState(propValue || '');

  useEffect(() => {
    if (typeof propValue === 'undefined') { return; }
    setValue(propValue);
  }, [ propValue ]);

  const onChange = (evt: React.ChangeEvent<HTMLSelectElement | HTMLInputElement>) => {
    launcherClient.setPlacementConstraint(name, evt.currentTarget.value);
  };


  return (
    <>
      <label htmlFor={ id }>{ name }</label> 
      <Show 
        when={ !disabled }
        fallback={
          <input disabled id={ id } className="input disabled" value={ value }/>
        }
      >
        <Show 
          when={ values.length }
          fallback={ 
            <input
              id={ id }
              value={ value }
              onChange={ onChange }
            />
          }
        >
          <Select
            id={ id }
            value={ value }
            onChange={ onChange }
          >
            <option key={ value } value="">Default</option>
            { values.map(value =>
              <option key={ value } value={ value }>{ value }</option>
            ) }
          </Select>
        </Show>
      </Show>
    </>
  );
}
