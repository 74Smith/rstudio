import React from 'react';

export function Errors({ error, ...rest }: { error: string } & React.HTMLAttributes<HTMLDivElement>) {
  return (
    <div { ...rest } className={ `decoration error ${rest.className ? rest.className : ''}` } >
      { error.split('\n').map((line, i) => <div key={ i }>{ line }</div>) }
    </div>
  );
}
