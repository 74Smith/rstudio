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

import React from 'react'
import ReactDOM from 'react-dom'
import {useRef, useState, useEffect} from 'react';
import './Modal.css';

const modalLayer = document.createElement('div');
modalLayer.className = 'rstudio-modal modal-layer';
document.body.appendChild(modalLayer)

const setLayerVisible = (show = true) => {
   modalLayer.classList.toggle('visible', show);
}

export interface IModalProps {
   title?: string;
   checkbox?: string;
   contents?: string;
   prompt?: string;
   input?: string;
   cancellable?: boolean;
   acceptText?: string;
   onDismiss?: (accepted: boolean, checked: boolean, input: string) => void;
   visible?: boolean;
   children?: React.ReactNode;
}

export default function Modal(props: IModalProps): JSX.Element {
   const inputRef = useRef<HTMLInputElement>(null);

   const [checked, setChecked] = useState(false);
   const [input, setInput] = useState(props.input || '');
   
   const [visible, setVisible] = useState(props.visible ?? false);

   useEffect(() => {
      setModalVisible(props.visible ?? false);
   }, [ props.visible ]);

   useEffect(() => {
      setInput(props.input || '');
   }, [ props.input ]);

   const toggleCheckbox = () => {
      setChecked(!checked);
   }

   const updatePrompt = (e: React.ChangeEvent<HTMLInputElement>) => {
      setInput(e.target.value);
   }

   const onCancel = () => {
      setModalVisible(false);
      props.onDismiss?.(false, false, '');
   }

   const onAccept = () => {
      setModalVisible(false);
      props.onDismiss?.(true, checked, input);
      return;
   }

   const setModalVisible = (show = true) => {
      setLayerVisible(show);
      if (show) {
         setTimeout(() => {
            inputRef.current?.select();
         });
      }
      setTimeout(() => {
         setVisible(show);
      }, show ? 0 : 150)
   }

   return ReactDOM.createPortal(
      <div className={`modal-dialog${visible ? ' visible' : ''}`} role="document">
         <div className="rstudio-modal modal-content">
            <div className="modal-header">
               <h4 className="modal-title">{props.title}</h4>
            </div>
            <div className="modal-body">
               {props.children}
               <p>{props.contents}</p>
               {!!props.prompt && props.prompt.length > 0 &&
                  <label style={{margin: '10px 0px 10px'}} >
                     {props.prompt}
                     <input
                        type="text"
                        ref={inputRef}
                        name="prompt"
                        style={{margin: '0px 10px'}}
                        size={48}
                        defaultValue={input}
                        onChange={updatePrompt}
                        onKeyUp={
                           (evt: React.KeyboardEvent<HTMLInputElement>) => {
                              if (evt.key === 'Enter') {
                                 onAccept();
                              }
                           }
                        }
                     />
                  </label>
               }
               {!!props.checkbox && props.checkbox.length > 0 &&
                  <label style={{margin: '10px 0 10px'}} >
                     <input type="checkbox" value={props.checkbox} checked={checked} onChange={toggleCheckbox} />
                     {props.checkbox}
                  </label>
               }
            </div>
            <div className="modal-footer">
               {props.cancellable &&
                  (<button type="button"
                     id="modalCancelBtn"
                     className="btn btn-default"
                     data-dismiss="modal"
                     onClick={onCancel}
                  >
                     Cancel
                  </button>)
               }
               <button id="modalOkBtn" type="button" className="btn btn-primary" onClick={onAccept}>{props.acceptText || 'Close'}</button>
            </div>
         </div>
      </div>,
      modalLayer
   );

}
