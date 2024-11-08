import React, { useCallback } from 'react';
import { DetailReveal, DetailRevealButton, getExpandedState, setExpandedState } from '../comps/DetailReveal';
import { Show } from '../comps/Show';
import { Errors } from '../comps/Errors';

export interface ProviderSectionProps {
  title: string
  logo: React.ReactNode
  actions?: React.ReactNode
  id: string
  disabled: boolean
  error?: string
  clearError?: () => void
}

export function ProviderSection({
  title,
  logo,
  actions,
  id,
  disabled,
  children,
  error,
  clearError
}: React.PropsWithChildren<ProviderSectionProps>) {

  const [ expanded, setExpanded ] = React.useState(getExpandedState(id));

  const onClick = useCallback(() => {
    setExpanded((expanded: boolean) => {
      setExpandedState(id, !expanded);
      return !expanded;
    });
  }, [ id ]);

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
        controls={ id }
        onClick={ onClick }
        title={ `${ expanded ? 'Collapse' : 'Expand' } ${ title } controls` }
        aria-label={ `${ expanded ? 'Collapse' : 'Expand' } ${ title } controls` }
      />
    </div>
    <DetailReveal expanded={ expanded }>
      { children }
    </DetailReveal>
    <Show when={ error }>
      <Errors 
        onClear={ clearError }
        error={ error! }
      />
    </Show>
  </div>
  );
}
