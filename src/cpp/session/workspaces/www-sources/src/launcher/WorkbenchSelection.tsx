import React, { useCallback, useMemo } from 'react';
import { useEffect, useState } from 'react';
import { JupyterLab, JupyterNotebook, VSCode } from '../client/Workbenches';
import { 
  LogoProps,
  JupyterLabLogo,
  JupyterNotebookLogo,
  RStudioLogo,
  VSCodeLogo 
} from '../comps/Icons';

import './WorkbenchSelection.css';

export interface WorkbenchSelectionProps {
  activeWorkbench?: string
  onSelectActiveWorkbench: (workbench: string) => void;
  workbenches: string[]
}

export default function WorkbenchSelection({
  activeWorkbench: propActiveWorkbench,
  onSelectActiveWorkbench,
  workbenches: propWorkbenches
}: WorkbenchSelectionProps): JSX.Element | null {

  const workbenches = useMemo(() => {
    return propWorkbenches.slice().sort();
  }, [ propWorkbenches ]);

  const [ activeWorkbench, setActiveWorkbench ] = useState(propActiveWorkbench);
  const [ selectedIndex, setSelectedIndex ] = useState(workbenches.findIndex(workbench => workbench === propActiveWorkbench));

  useEffect(() => {
    setActiveWorkbench(propActiveWorkbench);
    setSelectedIndex(workbenches.findIndex(workbench => workbench === propActiveWorkbench));
  }, [ propActiveWorkbench, workbenches ]);

  // create new visuals for availableEditors
  // sort them by alpha (default for string arrays with no comparator)
  const items = useMemo(() => {
    let items: React.ReactNode[];
    if (!workbenches.length) { 
      items = [ 
        <div key="no-wb-available" ref={ el => el?.focus() } tabIndex={ 0 }>
          All types of sessions are disabled in the Posit Workbench configuration. Please contact your system administrator for assistance.
        </div> 
      ];
    } else {
      items = workbenches.map(workbench => {
        if (!workbench) { return null; }

        const active = activeWorkbench === workbench;

        const props: LogoProps = {
          role: 'tab',
          onClick: () => { setActiveWorkbench(workbench); onSelectActiveWorkbench(workbench); },
          text: true,
          ...active && { className: 'selected', focus: true }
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
          tabIndex: -1,
          'data-active': active,
          'aria-controls': 'launcher-ui',
          'aria-selected': active,
          ...props 
        });

      });
    }
    return items;
  }, [ workbenches, activeWorkbench, onSelectActiveWorkbench ]);

  const onRef = useCallback((el: HTMLElement | null) => {
    el?.focus();
  }, []);

  return (
    <div 
      className="workbench-selection" 
      data-active-workbench={ activeWorkbench }
      tabIndex={ 0 }
      role="tablist"
      ref={ onRef }
      onFocus={ evt => {
        if (selectedIndex === -1) { return; }
        (evt.target.querySelector('[data-active="true"]') as HTMLElement)?.focus();
      } }
      onKeyUp={ evt => {
        let index = selectedIndex;
        switch (evt.code) {
        case 'ArrowLeft':
          index--;
          break;
        case 'ArrowRight':
          index++;
          break;
        case 'Home':
          index=0;
          break;
        case 'End':
          index = workbenches.length - 1;
          break;
        default:
          return;
        }
        // wrap index at ends
        index = (index + workbenches.length) % workbenches.length;

        setSelectedIndex(index);
        setActiveWorkbench(workbenches[index]);
        onSelectActiveWorkbench(workbenches[index]);
      } }
      aria-label="Selected editor"
    >
      { items }
    </div>
  );

}
