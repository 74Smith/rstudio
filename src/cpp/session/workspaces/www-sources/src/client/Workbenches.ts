export const JupyterLab = 'JupyterLab';
export const JupyterNotebook = 'Jupyter Notebook';
export const RStudio = 'RStudio'; // set to "RStudio" to maintain compatibility
export const VSCode = 'VS Code';
export const Positron = 'Positron';

import React from 'react';

import {
  JupyterLabLogo,
  JupyterNotebookLogo,
  RStudioLogo,
  VSCodeLogo,
  PositronLogo
} from '../comps/Icons';

export const Workbenches = [ JupyterLab, JupyterNotebook, Positron, RStudio, VSCode ];

export function getWorkbenchIcon(workbench: string, callerType: string, callerId: string, inline: boolean) {
  let comp = RStudioLogo;
  let id_suffix = "rs";
  switch(workbench) {
  case JupyterLab:
    comp = JupyterLabLogo;
    id_suffix = "jl";
    break;
  case JupyterNotebook:
    comp = JupyterNotebookLogo;
    id_suffix = "jn";
    break;
  case VSCode:
    comp = VSCodeLogo;
    id_suffix = "vs";
    break;
  case Positron:
    comp = PositronLogo;
    id_suffix = "pt";
    break;
  }

  const icon = React.createElement(comp, {
    id: `icon-for-${callerType}-${callerId}-${id_suffix}`,
    key: `icon-for-${callerType}-${callerId}-${id_suffix}`,
    width: inline ? 28 : 40,
    height: inline ? 28 : 40,
    baseClass: inline ? 'icon-container-inline' : undefined,
    style: {
      alignItems: 'flex-start',
      pointerEvents: 'none'
    },
    tabIndex: -1,
    'aria-label': `${[ RStudio, Positron ].includes(workbench) ? `${workbench} Pro` : workbench } ${callerType}`,
    'aria-hidden': true
  });

  return icon;
}
