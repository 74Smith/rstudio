/*
 * JobPage.tsx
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
import JobDetails from './JobDetails';
import JobOutput from './JobOutput';
import LoadSpinner from './LoadSpinner';
import Model from './Model';

interface IJobPageState {
   job: IJob | null,
}

interface IJobPageProps {
   id: string
}

class JobPage extends React.Component <IJobPageProps, IJobPageState> {
   private model: Model;

   constructor(props: any) {
      super(props);
      this.model = new Model();

      this.state = {
         job: null
     }
   }

   /**
    * Top-level render method for the server homepage
    */
   public render() {
      return this.state.job === null ?
         ( <LoadSpinner />) :
         ( <div id="view" className="jobs-page container">
             <div className="row">
               <div>
                  <div>
                     <JobDetails job={this.state.job} embedded={false} /> 
                  </div>
                  <h3>Output</h3>
                  <JobOutput job={this.state.job} 
                             remote={this.model} />
               </div>
             </div>
           </div>) 
   }

   public componentDidMount() {
      this.model.getJob(this.props.id, 
         (result: IJobResult) => {
            this.setState({ job: result.job });
            this.beginStreams();
         },
         (error: string) => {
            // TODO: handle error
         });
   }

   private beginStreams() {
      this.model.startJobStatusStream(this.props.id, (status: IJobStatusUpdate) => {
         if (this.state.job !== null) {
            const job = this.state.job;
            job.status = status.status;
            job.statusMessage = status.statusMessage;
            this.setState({"job": job});
         }
      });
   }
}

export default JobPage;
