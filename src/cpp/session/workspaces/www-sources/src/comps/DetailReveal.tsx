import React from 'react';

import './DetailReveal.css';


const DETAIL_SECTION_EXPANDED = 'detail-section-expanded';

export function getExpandedState(id: string) {
  if (!id) { return true; }
  try {
    const state = JSON.parse(localStorage.getItem(DETAIL_SECTION_EXPANDED) || '{}');
    return state[id] ?? true;
  } catch (e) {
    return true;
  }
}

export function setExpandedState(id: string, expanded: boolean) {
  if (!id) { return; }
  try {
    const state = JSON.parse(localStorage.getItem(DETAIL_SECTION_EXPANDED) || '{}');
    if (expanded) {
      delete state[id];
    } else {
      state[id] = expanded;
    }
    localStorage.setItem(DETAIL_SECTION_EXPANDED, JSON.stringify(state));
  } catch (e) {
    // ignore
  }
}

export interface DetailRevealProps extends React.HTMLAttributes<HTMLDivElement> {
  expanded: boolean
}

export function DetailReveal({ expanded, children, ...rest }: React.PropsWithChildren<DetailRevealProps>) {

  return (
    <div 
      className={ `detail-reveal-wrapper${expanded ? ' expanded' : ''}` }
      { ...rest }
    >
      <div 
        className="detail-reveal-content"
        { ...{
          inert: expanded ? undefined : 'true'
        } }
      >
        { children }
      </div>
    </div>
  );
}

export interface DetailRevealButtonProps extends React.HTMLAttributes<HTMLButtonElement> {
  expanded: boolean
  controls?: string
  onClick: () => void
}

export function DetailRevealButton({ expanded, controls, onClick, ...rest }: DetailRevealButtonProps) {
  return (
    <button 
      className="detail-reveal-button"
      { ...rest }
      aria-expanded={ expanded }
      aria-controls={ controls }
      onClick={ onClick }
    >
      <i className={ `bi ${expanded ? 'bi-chevron-down' : 'bi-chevron-up'}` }/>
    </button>
  );
}
