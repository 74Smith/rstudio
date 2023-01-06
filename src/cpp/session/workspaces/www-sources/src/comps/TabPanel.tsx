/*
 * TabPanel.tsx
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import React, { useMemo } from 'react';
import { useState, useEffect } from 'react';
import './TabPanel.css';

export interface ITabPanelProps {
  activeTab?: string 
  children?: React.ReactElement<ITabProps>[] | React.ReactElement<ITabProps>;
}

export default function TabPanel({ activeTab: propActiveTab, children }: ITabPanelProps): JSX.Element {

  const [ activeTab, setActiveTab ] = useState(propActiveTab);
  const [ selectedIndex, setSelectedIndex ] = useState(0);

  const childrenArray = useMemo(() => {
    return React.Children.toArray(children) as Array<React.ReactElement<ITabProps>>;
  }, [ children ]);

  useEffect(() => {
    const validActive = childrenArray.find(child => {
      const { title, index } = child.props;
      return activeTab === (index || title);
    });
    if (!activeTab || !validActive) {
      if (childrenArray[0]) {
        const { title, index } = childrenArray[0].props;
        setActiveTab(index || title);
        setSelectedIndex(0);
      }
    } else if (validActive) {
      const { title, index, onActivate } = validActive.props;
      onActivate?.(index || title);
      setSelectedIndex(childrenArray.indexOf(validActive));
    }
  }, [ childrenArray, activeTab ]);

  useEffect(() => {
    if (!propActiveTab) { return; }
    setActiveTab(propActiveTab);
  }, [ propActiveTab ]);

  return (
    <div className="rstudio-tab-panel">
      <div 
        className="tab-line" 
        role="tablist"
        tabIndex={ 0 }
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
            index = childrenArray.length - 1;
            break;
          default:
            return;
          }
          // wrap index at ends
          index = (index + childrenArray.length) % childrenArray.length;

          setSelectedIndex(index);
          const tab = childrenArray[index];
          setActiveTab(tab.props.index || tab.props.title);
        } }
      >
        { children ? React.Children.map(children, (child, i) => {
          const { title, index } = child.props;
          const tab = index || title;
          const isActive = activeTab === tab;
          return <button
            { ...{ ... isActive && { ref: el => { el?.focus(); } } } }
            key={ title }
            id={ `tab-${tab.toLowerCase().replace(/\s+/g, '-')}-${i}` }
            className={ `tab-title${activeTab === tab ? ' active' : ''}` }
            tabIndex={ -1 }
            onClick={ () => {
              setActiveTab(tab);
            } }
            role="tab"
            aria-selected={ isActive }
            aria-controls={ `tabpanel-${tab.toLowerCase().replace(/\s+/g, '-')}-${i}` }
            data-active={ isActive }
          >
            { title }
          </button>;
        }) : null }
      </div>
      <div className="tab-body">
        { children ? React.Children.map(children, (child, i) => {
          const { title, index } = child.props;
          const tab = index || title;
          const isActive = activeTab === tab;
          return <div
            id={ `tabpanel-${tab.toLowerCase().replace(/\s+/g, '-')}-${i}` }
            className={ `tab-wrapper${isActive ? ' active' : ''}` }
            key={ `wrapper-${title}` }
            role="tabpanel"
            aria-labelledby={ `tab-${tab.toLowerCase().replace(/\s+/g, '-')}-${i}` }
          >
            { child }
          </div>;
        }) : null }
      </div>
    </div>
  );
}

export interface ITabProps {
   title: string;
   index?: string;
   onActivate?: (index: string) => void;
   children?: React.ReactNode;
}

function Tab({ children }: ITabProps): JSX.Element {
  return (
    <div
      className="tab-content"   
    >
      { children }
    </div>
  );
}

export { Tab };
