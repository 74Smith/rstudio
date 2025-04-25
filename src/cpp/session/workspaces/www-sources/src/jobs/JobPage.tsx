/*
 * JobPage.tsx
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

import {
  IJob,
  IJobOutput,
  IJobResourceUtilization,
  IJobResult,
  IJobStatusUpdate,
  IAuditDetails,
  IAuditDetailsResult,
} from '../client/Interface';
import React from 'react';
import JobDetails from './JobDetails';
import JobOutput from './JobOutput';
import JobResources from './JobResources';
import LoadSpinner from '../LoadSpinner';
import JobClientAdapter from './JobClientAdapter';
import AuditDetails from './AuditDetails';
import { Alerts, error as alertError } from '../alerts/Alerts';

interface IJobPageState {
   job: IJob | null;
   output: IJobOutput[];
   resources: IJobResourceUtilization | null;
   audit_details: IAuditDetails | null;
   isReloading: boolean;
}

interface IJobPageProps {
   id: string
   audited: boolean
}

function isCompletedStatus(status: string) {
  const lstatus = status.toLowerCase();
  return lstatus === 'killed' || lstatus == 'finished' || lstatus == 'canceled' || lstatus == 'failed';
}

// max of 500k chars of output
const MAX_OUTPUT_SIZE = 512000;

/**
 * JobPage is the top-level component for the job details page.
 */
class JobPage extends React.Component <IJobPageProps, IJobPageState> {
   private model: JobClientAdapter;
   private output: React.RefObject<JobOutput>;
   private outputSize = 0;          // current size of output received
   private reloadSize = 0;          // if output stream restarted, stores new buffer
   private outputReloading = false; // output stream restarted and reload size < output size
   private reloadOutput: Array<IJobOutput> = []; // temp copy of reloaded content
   private maxSizeReached = false;

   constructor(props: IJobPageProps) {
     super(props);
     this.model = new JobClientAdapter(props.audited);
     this.output = React.createRef<JobOutput>();

     this.state = {
       job: null,
       output: [],
       resources: null,
       audit_details: null,
       isReloading: false,
     };
   }

   /**
    * Top-level render method for the job page
    */
   public render() {
     const running = this.state.job === null ? false : this.state.job.status === 'Running';
     const outputRunning = running && !this.maxSizeReached;

     return this.state.job === null ?
       ( <LoadSpinner />) :
       ( <div id="view" className="jobs-page container">
         <div className="row">
           <div>
             <div>
               <JobDetails job={ this.state.job } embedded={ false } model={ this.model } audited={ this.props.audited } auditedJobId={ this.props.id }/> 
             </div>
             {this.props.audited && this.state.audit_details && (
              <div>
                <AuditDetails audit_details= { this.state.audit_details } />
              </div>
             )}
            <div>
              <div className="job-output-header">
                <h3>Output</h3>
                { this.state.job.status === 'Running' && (
                  <div className="resources">
                    <JobResources resources={ this.state.resources } 
                      running={ running }/> 
                  </div>) }
              </div>
              <JobOutput ref={ this.output } output={ this.state.output } 
                running={ outputRunning } reloading={ this.state.isReloading } maxSizeReached={ this.maxSizeReached }/>
            </div>
           </div>
         </div>
         <Alerts />
       </div>); 
   }

   public componentDidMount() {
     this.model.getJob(this.props.id, 
       (result: IJobResult ) => {
         // Load the job into the UI
         this.setState({ job: result.job });

         // Begin streaming status, output, and resource use
         this.beginStreams();
       },
       (error: string) => {
         alertError('Get Job Error:', error);
       });
   }

   public componentWillUnmount() {
     this.model.endJobOutputStream();
     this.model.endJobResourceStream();
     this.model.endJobStatusStream();
   }

   private pollAuditedJob() {
    const maxPollingTime = 15 * 60 * 1000; // 15 minutes in milliseconds
    const initialPollInterval = 1000; // Start with 1 second
    const maxPollInterval = 30000; // Maximum interval of 30 seconds
    let pollInterval = initialPollInterval;
    const startTime = Date.now();
  
    const poll = () => {
      const elapsedTime = Date.now() - startTime;
  
      // Stop polling if the maximum polling time has been exceeded
      if (elapsedTime > maxPollingTime) {
        alertError('Polling Error:', 'Maximum polling time exceeded.');
        return;
      }
  
      this.model.getJob(
        this.props.id,
        (result: IJobResult) => {
          const job = result.job;
          if (job.auditing_status === 'completed') {
            // Auditing is completed, fetch audit details
            this.model.getAuditedJobDetails(
              this.props.id,
              (detailsResult: IAuditDetailsResult) => {
                this.setState({ audit_details: detailsResult.audit_details });
              },
              (error: string) => {
                alertError('Get Audited Job Details Error:', error);
              }
            );
          } else {
            // Increase the polling interval exponentially, up to the maximum interval
            pollInterval = Math.min(pollInterval * 2, maxPollInterval);
  
            // Continue polling after the updated interval
            setTimeout(poll, pollInterval);
          }
        },
        (error: string) => {
          alertError('Get Audited Job Error:', error);
  
          // Continue polling even if there is an error, with exponential backoff
          pollInterval = Math.min(pollInterval * 2, maxPollInterval);
          setTimeout(poll, pollInterval);
        }
      );
    };
  
    // Start polling
    poll();
  }

   private beginStreams() {
     // Stream job status
     this.model.startJobStatusStream(this.props.id, (status: IJobStatusUpdate) => {
       if (this.state.job !== null) {
         const job = this.state.job;

         // Begin streaming resource usage if the job enters the Run state while we're watching
         if (job.status !== 'Running' && status.status === 'Running') {
           this.beginResourceStream();
         }
         job.status = status.status;
         job.statusMessage = status.statusMessage;
         this.setState({ 'job': job });

         // Can only get resource utilization when it's running
         if (job.status !== 'Running') {
           this.model.endJobResourceStream();
         }

         if (isCompletedStatus(job.status)) {
           // job status is done changing
           this.model.endJobStatusStream();
           // job output should close after loading the content (i.e. after 5secs)
           this.model.setOutputStreamIdleTimeout(5000);

           if (this.props.audited) {
            this.pollAuditedJob()
          }
         }
       }
     });

     // Begin streaming resource usage if job is currently running
     if (this.state.job !== null && this.state.job.status === 'Running') {
       this.beginResourceStream();
     }

     // Stream output
     this.model.startJobOutputStream(this.props.id, (output: IJobOutput) => {
       if (this.maxSizeReached) {
         return;
       }
       const stream = this.state.output;
       const newSize = output.output.length;
       if (this.outputReloading) {
         this.setState({ "isReloading": true }); 
         if (newSize + this.reloadSize >= this.outputSize) {
           stream.length = 0;
           for (let i = 0; i < this.reloadOutput.length; i++)
             stream.push(this.reloadOutput[i]);
           stream.push(output);
           this.outputReloading = false;
           this.outputSize = this.reloadSize + newSize;
           this.setState({ 'output': stream });
           this.reloadOutput.length = 0;
           this.reloadSize = 0;
           return;
         }
         else {
           this.reloadSize += newSize;
           this.reloadOutput.push(output);
           return;
         }
       }
       stream.push(output);
       this.outputSize += newSize;

       if (this.outputSize > MAX_OUTPUT_SIZE) {
         this.maxSizeReached = true;
         this.model.endJobOutputStream();
       }
       this.setState({ 'output': stream, "isReloading": false });
     },
     // close handler for when output stream connection is closed, either on the server or aborted here
     () => {
       if (this.maxSizeReached)
         return;

       if (this.outputReloading) {
         this.reloadOutput.length = 0;
         this.reloadSize = 0;
       }
      
       this.outputReloading = true;
     });
   }

   private beginResourceStream()
   {
     this.model.startJobResourceStream(this.props.id, 
       (resources: IJobResourceUtilization) => {
         this.setState({ 'resources': resources });
       });
   }
}

export default JobPage;
