import React from 'react';

import './DetailReveal.css';

export interface DetailRevealProps extends React.HTMLAttributes<HTMLDivElement> {
  expanded: boolean
}

export function DetailReveal({ expanded, children, ...rest }: React.PropsWithChildren<DetailRevealProps>) {

  return (
    <div 
      className={ `detail-reveal-wrapper${expanded ? ' expanded' : ''}` }
      { ...rest }
    >
      <div className="detail-reveal-content">
        { children }
      </div>
    </div>
  );
}

export interface DetailRevealButtonProps extends React.HTMLAttributes<HTMLButtonElement> {
  expanded: boolean
  onClick: () => void
}

export function DetailRevealButton({ expanded, onClick, ...rest }: DetailRevealButtonProps) {
  return (
    <button 
      className="detail-reveal-button"
      { ...rest }
      onClick={ onClick }
    >
      <i className={ `bi ${expanded ? 'bi-chevron-down' : 'bi-chevron-up'}` }/>
    </button>
  );
}
