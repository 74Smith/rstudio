import React, { useContext, useEffect, useMemo, useState } from 'react';
import { ResourceLimit } from './LauncherModel';
import { resourceUnits, idName, fieldName } from './LauncherClient';
import { LauncherContext } from './LauncherProvider';
import { Show } from '../comps/Show';

function resetHint(maxValue?: string, units?: string) {
  // show hint if no error
  if (typeof maxValue === 'string' && typeof units === 'string') {
    // Show the maximum value as the hint if we know it
    return `Maximum ${maxValue} ${units}`;
  } else {
    // If we don't have a max, hide the hint for now
    return '';
  }
}

export function ResourceLimitField({
  type,
  value: propValue,
  defaultValue,
  maxValue,
  disabled
}: ResourceLimit & { disabled?: boolean }) {

  const launcherClient = useContext(LauncherContext);

  const id = `rstudio_label_${idName(type)}`;

  const units = useMemo(() => {
    return resourceUnits(type);
  }, [ type ]);

  const [ error, setError ] = useState('');
  const [ hint, setHint ] = useState(resetHint(maxValue, units));

  const [ value, setValue ] = useState(propValue ?? defaultValue ?? '');

  const name = useMemo(() => {
    const formatted = fieldName(type);
    if (typeof units !== 'string') { return formatted; }
    if (units === type) { return formatted; }
    return `${formatted}${ formatted !== units ? ` (${units})` : '' }`;
  }, [ type, units ]);

  useEffect(() => {
    setValue(propValue ?? defaultValue ?? '');
    const error = launcherClient.setResourceLimit(type, propValue ?? defaultValue ?? '');

    setError(error || '');

    if (error) {
      // clear hint on error
      setHint('');
      return; 
    }   
    
    setHint(resetHint(maxValue, units));
  }, [ defaultValue, launcherClient, maxValue, propValue, type, units ]);
  
  const onInput = (evt: React.FormEvent<HTMLInputElement>) => {
    setValue(evt.currentTarget.value);
  };

  const onBlur = () => {
    const error = launcherClient.setResourceLimit(type, value);

    setError(error || '');

    if (error) {
      // clear hint on error
      setHint('');
      return; 
    }   
    
    setHint(resetHint(maxValue, units));
  };

  return (
    <>
      <label htmlFor={ id }>{ name }</label> 
      <Show when={ !disabled }
        fallback={ 
          <input disabled id={ id } className="input disabled" value={ value }/>
        }
      >
        <input 
          id={ id }
          value={ value }
          min={ units ? 0 : undefined }
          max={ maxValue }
          onInput={ onInput }
          onBlur={ onBlur }
          type={ units ? 'number': 'text' }
        />
      </Show>
      <Show when={ hint && !disabled }>
        <div className={ `decoration hint ${disabled ? 'disabled' : ''}` }>{ hint }</div>
      </Show>
      <Show when={ error }>
        <div className="decoration error" >{ error }</div>
      </Show>
    </>
  );
}
