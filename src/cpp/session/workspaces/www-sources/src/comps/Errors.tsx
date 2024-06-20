import React from 'react';

export function Errors({ error, ...rest }: { error: string } & React.HTMLAttributes<HTMLDivElement>) {
  return (
    <div className="decoration error" { ...rest }>
      { error.split('\n').map((line, i) => <div key={ i }>{ line }</div>) }
    </div>
  );
}
