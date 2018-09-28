/*
 * LaunchModal.tsx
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

/* tslint:disable:no-reference */
/// <reference path="../../../../server/launcher/www-launcher/js/launcher.d.ts" />

import * as React from 'react';
import Model from './Model'

export interface IModalProps {
   remote: Model;
}

interface IModalState {
   title: string;
   ok: string;
}

export default class LaunchModal extends React.Component <IModalProps, IModalState> {
   private modal: React.RefObject<HTMLDivElement>;
   private body: React.RefObject<HTMLParagraphElement>;

   constructor(props: any) {
      super(props);
      this.state = {
         ok: "",
         title: "",
      };

      this.body = React.createRef<HTMLParagraphElement>();
      this.modal = React.createRef<HTMLDivElement>();
      this.launchProjectSession = this.launchProjectSession.bind(this);
   }

   public render() {
      return (
         <div className="modal fade" ref={this.modal} tabIndex={ -1 } role="dialog" aria-labelledby="launcher-modal">
           <div className="modal-dialog" role="document">
             <div className="modal-content">
               <div className="modal-header">
                 <button type="button" className="close" data-dismiss="modal" aria-label="Cancel"><span aria-hidden="true">&times;</span></button>
                 <h4 className="modal-title">{this.state.title}</h4>
               </div>
               <div className="modal-body">
                 <p ref={this.body}/>
               </div>
               <div className="modal-footer">
                 <button type="button" className="btn btn-default" data-dismiss="modal">
                   Cancel
                 </button>
                 <button type="button" className="btn btn-primary" id="launcher-modal-ok">
                   {this.state.ok}
                 </button>
               </div>
             </div>
           </div>
         </div>
      );
   }

   public launchProjectSession(project: IRecentProject | null, defaultName: string) {
      this.setState({
         ok: (project === null ? "Start Session": "Start Project"),
         title: (project === null ? "New R Session" : "New Project Session: " + project.name),
      })
      if (this.modal.current !== null &&
          this.body.current !== null) {
         launcherUi(this.body.current, {
            "default_name": defaultName,
            "launch_spec": null
         });
         $(this.modal.current).modal("show");
      }
   }
}
