import React, { useEffect, useState } from 'react';
import { useLauncher } from './LauncherProivder';
import { idName } from './launcher_client';

export function PlacementConstraintField({
  name,
  value: propValue,
  values,
  disabled
}: { name: string, value?: string, values: string[], disabled?: boolean }) {

  const id = `rstudio_label_${idName(name)}`;

  const launcherClient = useLauncher();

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
      { disabled ? 
        <div className="input disabled" id={ id } >
          { value }
        </div> :
        ( values.length ?
          <select
            id={ id }
            value={ value }
            onChange={ onChange }
          >
            <option key={ value } value="">Default</option>
            { values.map(value =>
              <option key={ value } value={ value }>{ value }</option>
            ) }
          </select>
          :
          <input
            id={ id }
            value={ value }
            onChange={ onChange }
          />
        )
      }
    </>
  );
}
