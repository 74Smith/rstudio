/*
 * Modal.tsx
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

export interface IModalProps {
   title: string;
   contents: string;
   cancellable: boolean;
   acceptText: string;
   onDismiss: (accepted: boolean) => void;
}

export default class Modal extends React.Component <IModalProps, {}> {
   private ele: HTMLDivElement;

   constructor(props: any) {
      super(props);
      this.show = this.show.bind(this);
      this.accept = this.accept.bind(this);
      this.cancel = this.cancel.bind(this);
   }

   public render() {
      return (
         <div className="modal fade" tabIndex={ -1 } role="dialog" ref={ this.show }>
           <div className="modal-dialog" role="document">
             <div className="modal-content">
               <div className="modal-header">
                 <button type="button" className="close" data-dismiss="modal" aria-label="Close"><span aria-hidden="true">&times;</span></button>
                 <h4 className="modal-title">{ this.props.title }</h4>
               </div>
               <div className="modal-body">
                 <p>{ this.props.contents }</p>
               </div>
               <div className="modal-footer">
                 { this.props.cancellable && 
                   ( <button type="button" 
                             className="btn btn-default" 
                             data-dismiss="modal"
                             onClick={this.cancel}>Cancel</button> ) }
                 <button type="button" className="btn btn-primary" onClick={this.accept}>{this.props.acceptText}</button>
               </div>
             </div>
           </div>
         </div>
      );
   }

   public cancel() {
      this.props.onDismiss(false);
   }

   public accept() {
      $(this.ele).modal("hide");
      this.props.onDismiss(true);
      return;
   }

   public show(e: HTMLDivElement) {
      if (e !== null) {
         this.ele = e;
         $(e).modal("show");
      }
   }
}
