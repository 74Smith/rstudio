/*
 * JobOutput.tsx
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

import Model from './Model'

interface IJobOutputProps {
   jobId: string;
   remote: Model;
}

export default class JobOutput extends React.Component <IJobOutputProps, {}> {
   private console: React.RefObject<HTMLDivElement>;

   constructor(props: IJobOutputProps) {
      super(props);

      this.console = React.createRef<HTMLDivElement>();
   }

   public render() {
      return <div ref={this.console} />
   }

   public componentDidMount() {
      this.props.remote.startJobOutputStream(this.props.jobId, (output: IJobOutput) => {
         if (this.console.current) {
            const emitted = document.createElement("span");
            emitted.innerText = output.output;
            emitted.className = "job-output-" + output.outputType;
            this.console.current.appendChild(emitted);
         }
      });
   }
}
