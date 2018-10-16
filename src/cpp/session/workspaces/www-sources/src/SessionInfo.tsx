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

interface ISessionInfoProps {
   session: ISession;
}

export default class SessionInfo extends React.Component <ISessionInfoProps, {}> {
   private modal: React.RefObject<HTMLDivElement>;

   constructor(props: any) {
      super(props);

      this.show = this.show.bind(this);
      this.modal = React.createRef<HTMLDivElement>();
   }

   public render() {
      const session = this.props.session;
      let suspended = false;

      const status = new Array<string>();
      if (session.running) {
         status.push("Running");
      }
      if (session.pending) {
         status.push("Pending");
      }
      if (session.idle) {
         status.push("Idle");
      }
      if (session.executing) {
         status.push("Executing");
      }

      if (status.length === 0) {
         status.push("Suspended");
         suspended = true;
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
               <form className="form-horizontal">
                  <div className="form-group">
                     <label className="col-sm-4 control-label">Name</label>
                     <div className="col-sm-6">
                       <p className="form-control-static">
                         {session.display_name}
                         {session.label && " (" + session.label + ")"}
                       </p>
                     </div>
                  </div>
                  <div className="form-group">
                     <label className="col-sm-4 control-label">Working Dir</label>
                     <div className="col-sm-6">
                       <p className="form-control-static">{session.working_dir}</p>
                     </div>
                  </div>
                  <div className="form-group">
                     <label className="col-sm-4 control-label">R Version</label>
                     <div className="col-sm-6">
                       <p className="form-control-static">
                         R { session.r_version } 
                         { session.r_version_label ? "(" + session.r_version_label + ")" : "" }
                       </p>
                     </div>
                  </div>
                  <div className="form-group">
                     <label className="col-sm-4 control-label">Status</label>
                     <div className="col-sm-6">
                       <p className="form-control-static">
                         { status.join(", ") }
                       </p>
                     </div>
                  </div>
                  { suspended &&
                     <div className="form-group">
                        <label className="col-sm-4 control-label">Suspended Size</label>
                        <div className="col-sm-6">
                          <p className="form-control-static">
                           { session.suspend_size_formatted }
                          </p>
                        </div>
                     </div>
                  }
                  <div className="form-group">
                     <label className="col-sm-4 control-label">Created</label>
                     <div className="col-sm-6">
                       <p className="form-control-static">
                        { session.created_formatted }
                       </p>
                     </div>
                  </div>
                  <div className="form-group">
                     <label className="col-sm-4 control-label">Last Used</label>
                     <div className="col-sm-6">
                       <p className="form-control-static">
                        { session.last_used_formatted }
                       </p>
                     </div>
                  </div>
               </form>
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
      }
   }
}
