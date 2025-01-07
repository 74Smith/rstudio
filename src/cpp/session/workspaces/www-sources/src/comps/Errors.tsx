import React from 'react';
import { Show } from './Show';

import './Errors.css';

export function Errors({ error, onClear, ...rest }: { error: string, onClear?: () => void } & React.HTMLAttributes<HTMLDivElement>) {
  return (
    <div { ...rest } className={ `decoration error ${rest.className ? rest.className : ''}` } >
      <Show when={ onClear }>
        <button className="close" onClick={ onClear }>&#10005;</button>
      </Show>
      { error.split('\n').map((line, i) => <div key={ i }>{ line }</div>) }
    </div>
  );
}
