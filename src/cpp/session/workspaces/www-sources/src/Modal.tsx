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
  checkbox: string;
  contents: string;
  cancellable: boolean;
  acceptText: string;
  onDismiss: (accepted: boolean, checked: boolean) => void;
}

interface IModalState {
  checked: boolean;
}

export default class Modal extends React.Component <IModalProps, IModalState> {
  private ele: HTMLDivElement;

  constructor(props: any) {
    super(props);
    this.state = {checked: false};
  }

  public toggleCheckbox = () => {
    this.setState(
      {checked: !this.state.checked}
    );
  }

   public render() {
      return (
         <div className="modal fade" tabIndex={ -1 } role="dialog" ref={this.show} data-backdrop="false">
           <div className="modal-dialog" role="document">
             <div id="rstudio-modal" className="modal-content">
               <div className="modal-header">
                 <h4 className="modal-title">{ this.props.title }</h4>
               </div>
               <div className="modal-body">
                 <p>{ this.props.contents }</p>
                 {!!this.props.checkbox && this.props.checkbox.length > 0 &&
                   <label style={{margin: '10px 0 10px'}} >
                     <input type="checkbox" value={this.props.checkbox} checked={this.state.checked} onChange={this.toggleCheckbox} />
                     {this.props.checkbox}
                   </label>
                 }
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

   public cancel = () => {
      this.props.onDismiss(false, false);
   }

   public accept = () => {
      $(this.ele).modal("hide");
      this.props.onDismiss(true, this.state.checked);
      return;
   }

   public show = (e: HTMLDivElement) => {
      if (e !== null) {
         this.ele = e;
         $(e).modal("show");
      }
   }
}
