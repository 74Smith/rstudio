/*
 * Modal.tsx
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

import * as React from 'react';

export interface IModalProps {
  title: string;
  checkbox: string;
  contents: string;
  prompt: string;
  input: string;
  cancellable: boolean;
  acceptText: string;
  onDismiss: (accepted: boolean, checked: boolean, input:string) => void;
}

interface IModalState {
  checked: boolean;
  input: string;
}

export default class Modal extends React.Component <IModalProps, IModalState> {
  private ele: HTMLDivElement;

  constructor(props: any) {
    super(props);
    this.state = {checked: false, input: props.input};
  }

  public toggleCheckbox = () => {
    this.setState(
      {checked: !this.state.checked}
    );
  }

  public updatePrompt = (e: React.ChangeEvent<HTMLInputElement>) => {
    this.setState(
      {input: e.target.value}
    );
  }

   public render() {
      return (
         <div className="modal fade" tabIndex={ -1 } role="dialog" ref={this.show} data-backdrop="false">
           <div className="modal-dialog" role="document">
             <div className="rstudio-modal modal-content">
               <div className="modal-header">
                 <h4 className="modal-title">{ this.props.title }</h4>
               </div>
               <div className="modal-body">
                 <p>{ this.props.contents }</p>
                 {!!this.props.prompt && this.props.prompt.length > 0 &&
                    <label style={{margin: '10px 0px 10px'}} >
                      { this.props.prompt }
                      <input type="text" name="prompt" style={{margin: '0px 10px'}} size={48} value={this.state.input} onChange={this.updatePrompt} />
                    </label>
                 }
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
                             id="modalCancelBtn"
                             className="btn btn-default" 
                             data-dismiss="modal"
                             onClick={this.cancel}>Cancel</button> ) }
                 <button id="modalOkBtn" type="button" className="btn btn-primary" onClick={this.accept}>{this.props.acceptText}</button>
               </div>
             </div>
           </div>
         </div>
      );
   }

   public cancel = () => {
      this.props.onDismiss(false, false, '');
   }

   public accept = () => {
      $(this.ele).modal("hide");
      this.props.onDismiss(true, this.state.checked, this.state.input);
      return;
   }

   public show = (e: HTMLDivElement) => {
      if (e !== null) {
         this.ele = e;
         const that = this;
         // dismiss properly on esc
         $(e).on('hide.bs.modal', () => {
            that.cancel();
         }); 
         $(e).modal("show");
         // focus on text input if present and accept on enter
         $(e).on('shown.bs.modal', () => {
            const input = $("[name='prompt']")[0];
            if (!!input) {
               $(input).on('keyup', (evt) => {
                  if (evt.keyCode === 13) {
                     that.accept();
                  }
               });
               input.focus();
            }
         });
      }
   }
}
