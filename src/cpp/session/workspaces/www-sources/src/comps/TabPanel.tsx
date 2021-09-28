/*
 * TabPanel.tsx
 *
 * Copyright (C) 2021 by RStudio, PBC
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

import React from "react";
import { useState, useEffect } from "react";
import './TabPanel.css'

export interface ITabPanelProps {
   children?: React.ReactElement<ITabProps>[] | React.ReactElement<ITabProps>;
}

export default function TabPanel({ children }: ITabPanelProps): JSX.Element {

   const [ activeTab, setActiveTab ] = useState('');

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
      }
   }, [ children, activeTab ])

   return (
      <div className="rstudio-tab-panel">
         <div className="tab-line">
            {children ? React.Children.map(children, child => {
               const { title, onActivate, index } = child.props;
               return <div 
                  key={title}
                  className={`tab-title${activeTab === (index || title) ? ' active' : ''}`}
                  onClick={() => {
                     onActivate?.(index || title);
                     setActiveTab(index || title);
                  }}
               >
                  {title}
               </div>;
            }) : null}
         </div>
         <div className="tab-body">
            {children ? React.Children.map(children, child => {
               const { title, index } = child.props
               return <div
                  className={`tab-wrapper${activeTab === (index || title) ? ' active' : ''}`}
                  key={`wrapper-${title}`}
               >
                  {child}
               </div>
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

function Tab({ children, ...props }: ITabProps): JSX.Element {
   return (
      <div
         className="tab-content"   
         {...props}
      >
         {children}
      </div>
   );
}

export { Tab };
