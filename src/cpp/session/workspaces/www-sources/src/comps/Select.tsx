import React from 'react';

import './Select.css';

export function Select({ style, ...props }: React.SelectHTMLAttributes<HTMLSelectElement>) {
  return (
    <div className="select select-wrapper" style={ style }>
      <select { ...props } />
      <svg aria-hidden="true" className="select-wrapper-arrow" viewBox="0 0 10 5">
        <path d="M 0 0 L 10 0 L 5 5z" /> 
      </svg>
    </div>
  );
}
