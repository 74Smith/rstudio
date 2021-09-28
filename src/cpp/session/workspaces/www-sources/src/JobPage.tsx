/*
 * JobPage.tsx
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

import {
   IJob,
   IJobOutput,
   IJobResourceUtilization,
   IJobResult,
   IJobStatusUpdate
} from './client/Interface';
import * as React from 'react';
import JobDetails from './JobDetails';
import JobOutput from './JobOutput';
import JobResources from './JobResources';
import LoadSpinner from './LoadSpinner';
import Model from './client/Model';

interface IJobPageState {
   job: IJob | null;
   output: IJobOutput[];
   resources: IJobResourceUtilization | null;
}

interface IJobPageProps {
   id: string
}

/**
 * JobPage is the top-level component for the job details page.
 */
class JobPage extends React.Component <IJobPageProps, IJobPageState> {
   private model: Model;
   private output: React.RefObject<JobOutput>;

   constructor(props: IJobPageProps) {
      super(props);
      this.model = new Model();
      this.output = React.createRef<JobOutput>();

      this.state = {
         job: null,
         output: [],
         resources: null
      }
   }

   /**
    * Top-level render method for the job page
    */
   public render() {
      const running = this.state.job === null ? false : this.state.job.status === "Running";
      return this.state.job === null ?
         ( <LoadSpinner />) :
         ( <div id="view" className="jobs-page container">
            <div className="row">
               <div>
                  <div>
                     <JobDetails job={this.state.job} embedded={false} /> 
                  </div>
                  <div className="job-output-header">
                     <h3>Output</h3>
                     { this.state.job.status === "Running" && (
                        <div className="resources">
                           <JobResources resources={this.state.resources} 
                              running={running}/> 
                        </div>) }
                  </div>
                  <JobOutput ref={this.output} output={this.state.output} 
                     running={running}/>
               </div>
            </div>
         </div>) 
   }

   public componentDidMount() {
      this.model.getJob(this.props.id, 
         (result: IJobResult) => {
            // Load the job into the UI
            this.setState({ job: result.job });

            // Begin streaming status, output, and resource use
            this.beginStreams();
         },
         (error: string) => {
            alert(error);
         });
   }

   private beginStreams() {
      // Stream job status
      this.model.startJobStatusStream(this.props.id, (status: IJobStatusUpdate) => {
         if (this.state.job !== null) {
            const job = this.state.job;

            // Begin streaming resource usage if the job enters the Run state while we're watching
            if (job.status !== "Running" && status.status === "Running") {
               this.beginResourceStream();
            }
            job.status = status.status;
            job.statusMessage = status.statusMessage;
            this.setState({"job": job});
         }
      });

      // Begin streaming resource usage if job is currently running
      if (this.state.job !== null && this.state.job.status === "Running") {
         this.beginResourceStream();
      }

      // Stream output
      this.model.startJobOutputStream(this.props.id, (output: IJobOutput) => {
         const stream = this.state.output;
         stream.push(output);
         this.setState({"output": stream});
      });
   }

   private beginResourceStream()
   {
      this.model.startJobResourceStream(this.props.id, 
         (resources: IJobResourceUtilization) => {
            this.setState({"resources": resources});
         });
   }
}

export default JobPage;
