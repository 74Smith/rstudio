/*
 * JobResources.tsx
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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

import * as React from 'react';

interface IJobResourcesProps {
   resources: IJobResourceUtilization;
}

/**
 * JobResources is a component that displays the streaming resource utilization from a job.
 */
export default class JobResources extends React.Component <IJobResourcesProps, {}> {
   constructor(props: IJobResourcesProps) {
      super(props);
   }

   public render() {
      const resources = this.props.resources;
      return (
         <div>
            <strong>CPU</strong> {resources.cpuPercent.toFixed(2)}%, {resources.cpuTime.toFixed(2)}s
            &nbsp; &nbsp; 
            <strong>Mem</strong> {resources.residentMemory.toFixed(2)}M res, {resources.virtualMemory.toFixed(2)}M virtual
         </div>);
   }
}
