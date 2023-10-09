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
import React from 'react';

import './Icons.css';
import { JupyterLab, JupyterNotebook, RStudio, VSCode } from '../client/Workbenches';

export interface IconProps extends React.HTMLAttributes<HTMLButtonElement> {
  width?: number
  height?: number
  text?: string
  href: string
  'data-active'?: boolean;
}

const Icon = React.forwardRef<HTMLButtonElement, IconProps>(function({
  width = 40,
  height = width,
  className = '',
  text,
  title,
  href,
  ...rest
}: IconProps, ref): JSX.Element {
  return <button
    ref={ ref }
    title={ title || text } 
    aria-label={ title || text }
    className={ `icon-container${ className ? ` ${className}` : ''}` }
    { ...rest }
  >
    <img className="icon-image" src={ href } style= { { height, width } } role="presentation" alt=""/>
    { !text ? null
      :
      <div className="icon-text">{ text }</div>
    }
  </button>;
});

Icon.displayName = 'Icon';
export default Icon;

export type LogoProps = Omit<IconProps, 'href' | 'text'> & { text?: boolean }

const newSessionTitle = (text?: string) => {
  if (!text) { return ''; }
  return `New ${text} session`;
};

const RStudioLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function({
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

RStudioLogo.displayName = 'RStudioLogo';
export { RStudioLogo };

const JupyterLabLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function({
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

JupyterLabLogo.displayName = 'JupyterLabLogo';
export { JupyterLabLogo };

const JupyterNotebookLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function({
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

JupyterNotebookLogo.displayName = 'JupyterNotebookLogo';
export { JupyterNotebookLogo };

const VSCodeLogo = React.forwardRef<HTMLButtonElement, LogoProps>(function({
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

VSCodeLogo.displayName = 'VSCodeLogo';
export { VSCodeLogo };