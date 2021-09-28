/*
 * JobResources.tsx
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

import {IJobResourceUtilization} from './client/Interface';
import * as React from 'react';

interface IJobResourcesProps {
   resources: IJobResourceUtilization | null;
   running: boolean;
}

/**
 * JobResources is a component that displays the streaming resource utilization from a job.
 */
export default class JobResources extends React.Component <IJobResourcesProps> {
   constructor(props: IJobResourcesProps) {
      super(props);
   }

   public render() {
      const resources = this.props.resources;
      if (resources === null)
      {
         if (this.props.running) {
            // If the job is running, we'll get resources soon, so draw some placeholders
            return (
               <div>
                  <strong>CPU</strong> &mdash;
                  &nbsp; &nbsp; 
                  <strong>Mem</strong> &mdash;
               </div>);
         }
         else
         {
            // Job is not running; just return an empty div
            return <div />;
         }
      }
      else
      {
         // We have resources to draw
         const hasCpuPercent = resources.hasOwnProperty("cpuPercent");
         const hasCpuTime = resources.hasOwnProperty("cpuTime");
         const hasResidentMemory = resources.hasOwnProperty("residentMemory");
         const hasVirtualMemory = resources.hasOwnProperty("virtualMemory");
         
         let cpuResourceStr = "";
         if (hasCpuPercent)
         {
            cpuResourceStr += `${resources.cpuPercent.toFixed(2)}%`;
            if (hasCpuTime)
            {
               cpuResourceStr += ", ";
            }
         }

         if (hasCpuTime)
         {
            cpuResourceStr += `${resources.cpuTime.toFixed(2)}s`;
         }

         let memoryResourceStr = "";
         if (hasResidentMemory)
         {
            memoryResourceStr += `${resources.residentMemory.toFixed(2)}M res`;
            if (hasVirtualMemory)
            {
               memoryResourceStr += ", ";
            }
         }

         if (hasVirtualMemory)
         {
            memoryResourceStr += `${resources.virtualMemory.toFixed(2)}M virtual`;
         }

         return (
            <div className="job-resources">
               <strong>CPU</strong> <span className="stat">{cpuResourceStr}</span>
               &nbsp; &nbsp; 
               <strong>Mem</strong> <span className="stat">{memoryResourceStr}</span>
            </div>);
      }
   }
}
