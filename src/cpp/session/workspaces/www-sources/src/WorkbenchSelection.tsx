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
    items = [ <div key="no-wb-available">All types of sessions were disabled in the Posit Workbench configuration. Please contact your system administrator for assistance.</div> ];
  } else {
    items = workbenches.slice().sort().map(workbench => {
      if (!workbench) { return null; }

      const props: LogoProps = {
        onClick: () => { setActiveWorkbench(workbench); onSelectActiveWorkbench(workbench); },
        text: true,
        ...activeWorkbench === workbench && { className: 'selected' }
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

      return React.createElement(comp, { key: workbench, ...props });
    });
  }

  return (
    <div className="workbench-selection" data-active-workbench={ activeWorkbench }>
      { items }
    </div>
  );

}
