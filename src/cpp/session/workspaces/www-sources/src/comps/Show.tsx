import React from 'react';

export interface ShowProps {
  when: unknown
  children?: React.ReactNode
  fallback?: React.ReactNode
}

export function Show({ when, fallback, children }: ShowProps) {

  return <>{ !when ? (fallback ?? null) : (children ?? null) }</>;
}
