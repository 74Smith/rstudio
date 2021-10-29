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

import React from 'react';
import ReactDOM from 'react-dom';
import { useRef, useState, useEffect } from 'react';
import './Modal.css';

const modalLayer = document.createElement('div');
modalLayer.className = 'rstudio-modal modal-layer';
document.body.appendChild(modalLayer);

const setLayerVisible = (show = true) => {
  modalLayer.classList.toggle('visible', show);
};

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

export default function Modal({
  title,
  checkbox,
  contents,
  prompt,
  input: propInput,
  cancellable,
  acceptText,
  onDismiss,
  visible: propVisible,
  children
}: IModalProps): JSX.Element | null {
  const inputRef = useRef<HTMLInputElement>(null);

  const [ checked, setChecked ] = useState(false);
  const [ input, setInput ] = useState(propInput || '');

  const [ visible, setVisible ] = useState(propVisible ?? false);

  useEffect(() => {
    setModalVisible(propVisible ?? false);
  }, [ propVisible ]);

  useEffect(() => {
    setInput(propInput || '');
  }, [ propInput, visible ]);

  const toggleCheckbox = () => {
    setChecked(!checked);
  };

  const updatePrompt = (e: React.ChangeEvent<HTMLInputElement>) => {
    setInput(e.target.value);
  };

  const onCancel = () => {
    setModalVisible(false);
    onDismiss?.(false, false, '');
  };

  const onAccept = () => {
    setModalVisible(false);
    onDismiss?.(true, checked, input);
    return;
  };

  const setModalVisible = (show = true) => {
    setLayerVisible(show);
    if (show) {
      setTimeout(() => {
        inputRef.current?.select();
      }, 100);
    }
    setTimeout(
      () => {
        setVisible(show);
      },
      show ? 0 : 150
    );
  };

  useEffect(() => {
    const onKeyUp = (evt: KeyboardEvent) => {
      if (evt.key === 'Escape') {
        setModalVisible(false);
        onDismiss?.(false, false, '');
      }
    };
    if (visible) {
      window.addEventListener('keyup', onKeyUp);
    } else {
      window.removeEventListener('keyup', onKeyUp);
    }
    
    return () => {
      window.removeEventListener('keyup', onKeyUp);
    };
  }, [ visible, onDismiss ]);
   
  // either return no element, so nothing is added to DOM,
  // or return a portal to the element using the modal-layer
  return !visible ?
    null
    :
    ReactDOM.createPortal(
      <div className={ `modal-dialog${visible ? ' visible' : ''}` } role="document">
        <div className="rstudio-modal modal-content">
          <div className="modal-header">
            <h4 className="modal-title">{ title }</h4>
          </div>
          <div className="modal-body">
            { children }
            <p>{ contents }</p>
            { prompt && prompt.length > 0 && (
              <div className="form-group">
                <div>{ prompt }</div>
                <div className="input-group">
                  <input
                    className="form-control"
                    type="text"
                    ref={ inputRef }
                    name="prompt"
                    size={ 48 }
                    defaultValue={ input }
                    onChange={ updatePrompt }
                    onKeyUp={ (evt: React.KeyboardEvent<HTMLInputElement>) => {
                      if (evt.key === 'Enter') {
                        onAccept();
                      }
                    } }
                  />
                </div>
              </div>
            ) }
            { !!checkbox && checkbox.length > 0 && (
              <label style={ { margin: '10px 0 10px' } }>
                <input
                  type="checkbox"
                  value={ checkbox }
                  checked={ checked }
                  onChange={ toggleCheckbox }
                />
                { checkbox }
              </label>
            ) }
          </div>
          <div className="modal-footer">
            { cancellable && (
              <button
                type="button"
                id="modalCancelBtn"
                className="btn btn-default"
                data-dismiss="modal"
                onClick={ onCancel }
              >
                Cancel
              </button>
            ) }
            <button id="modalOkBtn" type="button" className="btn btn-primary" onClick={ onAccept }>
              { acceptText || 'Close' }
            </button>
          </div>
        </div>
      </div>,
      modalLayer
    );
}
