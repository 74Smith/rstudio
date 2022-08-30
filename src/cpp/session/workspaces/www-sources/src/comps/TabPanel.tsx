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

import React from 'react';
import { useState, useEffect } from 'react';
import './TabPanel.css';

export interface ITabPanelProps {
  activeTab?: string 
  children?: React.ReactElement<ITabProps>[] | React.ReactElement<ITabProps>;
}

export default function TabPanel({ activeTab: propActiveTab, children }: ITabPanelProps): JSX.Element {

  const [ activeTab, setActiveTab ] = useState(propActiveTab);

  useEffect(() => {
    const childrenArray = React.Children.toArray(children) as Array<React.ReactElement<ITabProps>>;
    const validActive = childrenArray.find(child => {
      const { title, index } = child.props;
      return activeTab === (index || title);
    });
    if (!activeTab || !validActive) {
      if (childrenArray[0]) {
        const { title, index } = childrenArray[0].props;
        setActiveTab(index || title);
      }
    } else if (validActive) {
      const { title, index, onActivate } = validActive.props;
      onActivate?.(index || title);
    }
  }, [ children, activeTab ]);

  useEffect(() => {
    if (!propActiveTab) { return; }
    setActiveTab(propActiveTab);
  }, [ propActiveTab ]);

  return (
    <div className="rstudio-tab-panel">
      <div className="tab-line" role="tablist">
        { children ? React.Children.map(children, (child, i) => {
          const { title, index } = child.props;
          const tab = index || title;
          const isActive = activeTab === tab;
          return <button
            { ...{ ... isActive && { ref: el => { el?.focus(); } } } }
            key={ title }
            role="tab"
            id={ `tabpanel-${tab.toLowerCase().replace(/\s+/g, '-')}-${i}` }
            className={ `tab-title${activeTab === tab ? ' active' : ''}` }
            tabIndex={ 0 }
            onClick={ () => {
              setActiveTab(tab);
            } }
          >
            { title }
          </button>;
        }) : null }
      </div>
      <div className="tab-body">
        { children ? React.Children.map(children, (child, i) => {
          const { title, index } = child.props;
          const tab = index || title;
          return <div
            role="tabpanel"
            aria-labelledby={ `tabpanel-${tab.toLowerCase().replace(/\s+/g, '-')}-${i}` }
            className={ `tab-wrapper${activeTab === tab ? ' active' : ''}` }
            key={ `wrapper-${title}` }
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
