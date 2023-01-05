import React from 'react';
import { useEffect, useState } from 'react';
import { JupyterLab, JupyterNotebook, VSCode } from './client/Workbenches';
import { 
  LogoProps,
  JupyterLabLogo,
  JupyterNotebookLogo,
  RStudioLogo,
  VSCodeLogo 
} from './comps/Icons';

import './WorkbenchSelection.css';

export interface WorkbenchSelectionProps {
  activeWorkbench?: string
  onSelectActiveWorkbench: (workbench: string) => void;
  workbenches: string[]
}

export default function WorkbenchSelection({
  activeWorkbench: propActiveWorkbench,
  onSelectActiveWorkbench,
  workbenches
}: WorkbenchSelectionProps): JSX.Element | null {

  const [ activeWorkbench, setActiveWorkbench ] = useState(propActiveWorkbench);

  useEffect(() => {
    setActiveWorkbench(propActiveWorkbench);
  }, [ propActiveWorkbench ]);

  // create new visuals for availableEditors
  // sort them by alpha (default for string arrays with no comparator)
  let items: React.ReactNode[];
  if (!workbenches.length) { 
    items = [ 
      <div key="no-wb-available" ref={ el => el?.focus() } tabIndex={ 0 }>
        All types of sessions are disabled in the Posit Workbench configuration. Please contact your system administrator for assistance.
      </div> 
    ];
  } else {
    items = workbenches.slice().sort().map((workbench, index) => {
      if (!workbench) { return null; }

      const active = activeWorkbench === workbench;

      const props: LogoProps = {
        onClick: () => { setActiveWorkbench(workbench); onSelectActiveWorkbench(workbench); },
        tabIndex: 0,
        text: true,
        focus: !propActiveWorkbench && !index, 
        ...active && { className: 'selected' }
      };

      let comp = RStudioLogo;
      switch(workbench) {
      case JupyterLab:
        comp = JupyterLabLogo;
        break;
      case JupyterNotebook:
        comp = JupyterNotebookLogo;
        break;
      case VSCode:
        comp = VSCodeLogo;
        break;
      }

      // automatically focus the first element in the list of items
      return React.createElement(comp, { 
        key: workbench, 
        ...props 
      });

    });
  }

  return (
    <div 
      className="workbench-selection" 
      data-active-workbench={ activeWorkbench }
    >
      { items }
    </div>
  );

}
