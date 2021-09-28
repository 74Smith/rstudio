/*
 * JobOutput.tsx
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

import { IJobOutput } from "./client/Interface";
import * as React from "react";

interface IJobOutputProps {
   output: IJobOutput[];
   running: boolean;
}

/**
 * JobOutput is a component that displays the streaming output from a job.
 */
export default class JobOutput extends React.Component<IJobOutputProps> {
   private console: React.RefObject<HTMLDivElement>;

   constructor(props: IJobOutputProps) {
      super(props);

      this.console = React.createRef<HTMLDivElement>();
   }

   public render() {
      const outputs = this.props.output.map((o: IJobOutput, index: number): JSX.Element => {
         return (
            <span key={index} className={"job-output-" + o.outputType}>
               {o.output}
            </span>
         );
      });
      return (
         <div className="job-output">
            <div ref={this.console}>{outputs}</div>
            {this.props.running && <div className="loader" />}
         </div>
      );
   }
}
