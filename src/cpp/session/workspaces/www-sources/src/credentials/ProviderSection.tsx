import React, { useCallback } from 'react';
import { DetailReveal, DetailRevealButton } from '../comps/DetailReveal';
import { Show } from '../comps/Show';
import { Errors } from '../comps/Errors';

const PROVIDER_SECTION_EXPANDED = 'provider-section-expanded';

function getExpandedState(id: string) {
  try {
    const state = JSON.parse(localStorage.getItem(PROVIDER_SECTION_EXPANDED) || '{}');
    return state[id] ?? true;
  } catch (e) {
    return true;
  }
}

function setExpandedState(id: string, expanded: boolean) {
  try {
    const state = JSON.parse(localStorage.getItem(PROVIDER_SECTION_EXPANDED) || '{}');
    state[id] = expanded;
    localStorage.setItem(PROVIDER_SECTION_EXPANDED, JSON.stringify(state));
  } catch (e) {
    // ignore
  }
}

export interface ProviderSectionProps {
  title: string
  logo: React.ReactNode
  actions?: React.ReactNode
  id: string
  disabled: boolean
  error?: string
}

export function ProviderSection({
  title,
  logo,
  actions,
  id,
  disabled,
  children,
  error
}: React.PropsWithChildren<ProviderSectionProps>) {

  const [ expanded, setExpanded ] = React.useState(getExpandedState(id));

  const onClick = useCallback(() => {
    setExpanded(!expanded);
    setExpandedState(id, !expanded);
  }, [ expanded, id ]);

  return (<div 
    className={ `credential-control ${disabled ? 'disabled': ''}` } 
    id={ id }
    { ...disabled && { inert: 'true' } }
  >
    <div className="provider-title">
      { logo }
      <div className="title-text">{ title }</div>
      { actions }
      <DetailRevealButton 
        expanded={ expanded } 
        onClick={ onClick }
      />
    </div>
    <DetailReveal expanded={ expanded }>
      { children }
    </DetailReveal>
    <Show when={ error }>
      <Errors error={ error! }/>
    </Show>
  </div>
  );
}
