/*
 * SessionInfo.tsx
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

import JobList from "./JobList"
import Model from "./Model"
import SessionDetails from "./SessionDetails"

interface ISessionInfoProps {
   session: ISession;
   remote: Model;
}

interface ISessionInfoState {
   jobs: IJob[] | null;
   job_error: string;
}

export default class SessionInfo extends React.Component <ISessionInfoProps, ISessionInfoState> {
   private modal: React.RefObject<HTMLDivElement>;

   constructor(props: any) {
      super(props);
      this.state = { 
         job_error: "",
         jobs: null, 
      };

      this.show = this.show.bind(this);
      this.modal = React.createRef<HTMLDivElement>();
   }

   public render() {
      const session = this.props.session;

      let jobs: IJob[] | null = null;
      if (this.state.jobs !== null) {
         jobs = this.state.jobs.sort((a: IJob, b: IJob) => 
            (new Date(b.submissionTime) > new Date(a.submissionTime)) ? 1 : -1
         );
      }

      return(
       <div className="modal fade" ref={this.modal} tabIndex={ -1 } role="dialog">
         <div className="modal-dialog" role="document">
           <div className="modal-content">
             <div className="modal-header">
               <button type="button" className="close" data-dismiss="modal" aria-label="Cancel"><span aria-hidden="true">&times;</span></button>
               <h4 className="modal-title">Session Info: {session.display_name}</h4>
             </div>
             <div className="modal-body">
               { !session.jobs &&
                  <SessionDetails session={session} /> } 
               { session.jobs && 
                  <div className="session-info-tabs">
                     <ul className="nav nav-tabs">
                        <li role="presentation" className="active">
                           <a href={ "#session-" + session.id + "-details" }
                              aria-controls={ "session" + session.id + "-details" }
                              role="tab" data-toggle="tab">Session</a>
                        </li>
                        <li role="presentation">
                           <a href={ "#session-" + session.id + "-jobs" }
                              aria-controls={ "job" + session.id + "-details" }
                              role="tab" data-toggle="tab">Jobs</a>
                        </li>
                     </ul>
                     <div className="tab-content">
                        <div role="tabpanel" className="tab-pane active"
                             id={ "session-" + session.id + "-details"} >
                           <SessionDetails session={session} />
                        </div>
                        <div role="tabpanel" className="tab-pane"
                             id={ "session-" + session.id + "-jobs"} >
                          {this.state.job_error && 
                             <span className="error">{this.state.job_error}</span>
                          }
                          {jobs === null &&
                             <span className="loading">Loading jobs...</span>
                          }
                          {jobs !== null &&
                             <JobList jobs={jobs} />
                          }
                        </div>
                     </div>
                  </div>
               }
             </div>
             <div className="modal-footer">
               <button type="button" className="btn btn-primary" data-dismiss="modal">
                 OK
               </button>
             </div>
           </div>
         </div>
       </div>
      );
   }

   public show(): void {
      if (this.modal.current !== null) {
         $(this.modal.current).modal("show");

         // If this session has jobs but we haven't loaded them yet, make an RPC now to retrieve
         // detailed job information.
         if (this.props.session.jobs && this.state.jobs === null) {
            this.props.remote.getSessionJobs(this.props.session, 
               (result: ISessionJobResult) => {
                  this.setState({
                     jobs: result.jobs
                  });
               },
               (error: string) => {
                  this.setState({
                     job_error: error,
                     jobs: [],
                  });
               });
         }
      }
   }
}
