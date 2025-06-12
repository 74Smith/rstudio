/*
 * Icons.tsx
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import rstudioLogo from '../images/logoRStudioIcon.svg';
import jupyterLabLogo from '../images/jupyterLab.svg';
import jupyterNotebookLogo from '../images/jupyterNotebook.svg';
import vsCodeLogo from '../images/vsCode.svg';
import positronLogo from '../images/positron.svg';
import React from 'react';
import { JupyterLab, JupyterNotebook, RStudio, VSCode, Positron } from '../client/Workbenches';
import { Show } from './Show';

import './Icons.css';

export interface IconProps extends React.HTMLAttributes<HTMLButtonElement> {
  width?: number
  height?: number
  text?: string
  baseClass?: string
  href: string
  'data-active'?: boolean;
}

const Icon = React.forwardRef<HTMLButtonElement, IconProps>(function Icon({
  width = 40,
  height = width,
  className = '',
  baseClass,
  text,
  title,
  href,
  children,
  ...rest
}: IconProps, ref): JSX.Element {
  return <button
    ref={ ref }
    title={ title || text } 
    aria-label={ title || text }
    className={ `${ baseClass ? ` ${baseClass}` : 'icon-container'}${ className ? ` ${className}` : ''}` }
    { ...rest }
  >
    <img className="icon-image" src={ href } style= { { height, width } } role="presentation" alt=""/>
    { !text ? null
      :
      <div className="icon-text">{ text }</div>
    }
    { children }
  </button>;
});

export default Icon;

export type LogoProps = Omit<IconProps, 'href' | 'text'> & { text?: boolean }

const newSessionTitle = (text?: string) => {
  if (!text) { return ''; }
  return `New ${text} session`;
};

export const RStudioLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function RStudioLogo({
  text,
  ...props
}: LogoProps, ref): JSX.Element {
  return <Icon 
    ref={ ref }
    { ...props } 
    text={ text ? `${RStudio} Pro` : '' } 
    title={ newSessionTitle(`${RStudio} Pro`) } 
    href={ rstudioLogo } 
  />;
});

export const JupyterLabLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function JupyterLabLogo({
  text,
  ...props
}: LogoProps, ref): JSX.Element {
  return <Icon 
    ref={ ref }
    { ...props } 
    text={ text ? JupyterLab : '' } 
    title={ newSessionTitle(JupyterLab) }
    href={ jupyterLabLogo } 
  />;
});

export const JupyterNotebookLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function JupyterNotebookLogo({
  text,
  ...props
}: LogoProps, ref): JSX.Element {
  return <Icon 
    ref={ ref }
    { ...props } 
    text={ text ? JupyterNotebook : '' } 
    title={ newSessionTitle(JupyterNotebook) }
    href={ jupyterNotebookLogo } 
  />;
});

export const VSCodeLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function VSCodeLogo({
  text,
  ...props
}: LogoProps, ref): JSX.Element {
  return <Icon 
    ref={ ref }
    { ...props } 
    text={ text ? VSCode : '' } 
    title={ newSessionTitle(VSCode) }
    href={ vsCodeLogo } 
  />;
});

export const PositronLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function PositronLogo({
  text,
  ...props
}: LogoProps, ref): JSX.Element {
  return <Icon
    ref = { ref }
    { ...props }
    text={ text ? `${Positron} Pro` : '' } 
    title={ newSessionTitle(`${Positron} Pro`) } 
    href={ positronLogo }
  >
    <Show when={ text }>
      <div style={ { 
        position: 'absolute',
        bottom: '0',
        right: '0',
        fontSize: 'var(--font-small)',
        backgroundColor: 'var(--primary)',
        color: 'var(--primary-fg)',
        borderTopLeftRadius: '0.6rem',
        padding: '0.25rem 0.2rem 0.2rem 0.45rem'
      } }>
      Preview
      </div>
    </Show>
  </Icon>;
});
