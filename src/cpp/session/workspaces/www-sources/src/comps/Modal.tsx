/*
 * Modal.tsx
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

import React, { createRef, useCallback } from 'react';
import ReactDOM from 'react-dom';
import { useRef, useState, useEffect } from 'react';
import './Modal.css';

const modalLayer = document.createElement('div');
modalLayer.className = 'rstudio-modal modal-layer';
document.body.appendChild(modalLayer);

// create a focus trap for people who tab into the document
// from outside of it. Focus will be automatically forwarded
// to the modalLayer, which forwards focus to any dialog
const focusTrap = document.createElement('div');
focusTrap.style.position = 'fixed';
focusTrap.className = 'visually-hidden';
focusTrap.tabIndex = 0;
focusTrap.addEventListener('focus', () => {
  modalLayer.focus();
});

const appLayer = document.getElementById('app') as HTMLDivElement | undefined;

const setLayerVisible = (show = true) => {
  modalLayer.classList.toggle('visible', show);
  modalLayer.tabIndex = show ? 0 : -1;
  modalLayer.setAttribute('aria-hidden', `${!show}`);
  appLayer?.setAttribute('aria-hidden', `${show}`);
  if (show) { 
    document.body.prepend(focusTrap);
    appLayer?.setAttribute('inert', ''); 
  } else { 
    focusTrap.remove();
    appLayer?.removeAttribute('inert'); 
  }
};

type DismissFn = (accepted: boolean, checked: boolean, input: string) => void;

export interface IModalProps {
  title?: string;
  checkbox?: string;
  contents?: string;
  prompt?: string;
  input?: string;
  cancellable?: boolean;
  cancelText?: string;
  acceptText?: string;
  onDismiss?: DismissFn;
  disableDismiss?: boolean;
  visible?: boolean;
  children?: React.ReactNode;
  maxHeight?: string;
  actions?: React.ReactNode;
  autoFocus?: boolean
}

const dismissals = new Set<DismissFn>();
const addDismissal = (fn?: DismissFn) => {
  if (fn) {
    dismissals.add(fn);
    setLayerVisible(!!dismissals.size);
  }
};
const removeDismissal = (fn?: DismissFn) => {
  if (fn) {
    dismissals.delete(fn);
    setLayerVisible(!!dismissals.size);
  }
};
const dismissOthers = (fn?: DismissFn) => {
  if (fn) {
    for (const dismiss of dismissals) {
      if (fn !== dismiss) {
        dismiss(false, false, '');
      }
    }
  }
};

let timerId = -1;
let openerEl: HTMLElement | null = null;

export default function Modal({
  title,
  checkbox,
  contents,
  prompt,
  input: propInput,
  cancellable,
  cancelText = 'Cancel',
  acceptText,
  onDismiss,
  visible: propVisible,
  children,
  maxHeight,
  actions,
  autoFocus = true,
  disableDismiss = false
}: IModalProps): JSX.Element | null {
  const inputRef = useRef<HTMLInputElement>(null);

  const [ checked, setChecked ] = useState(false);
  const [ input, setInput ] = useState(propInput || '');

  const [ rendered, setRendered ] = useState(propVisible ?? false);

  const dialogRef = createRef<HTMLDivElement>();

  useEffect(() => {
    const setModalVisible = (show = true) => {
      window.clearTimeout(timerId);
      if (!show) {
        const returnFocusEl = openerEl;
        timerId = window.setTimeout(() => {
          setRendered(false);
          returnFocusEl?.focus();
        }, 150);
      } else {
        openerEl = document.activeElement as HTMLElement;
        setRendered(true);
        timerId = window.setTimeout(() => {
          inputRef.current?.select();
        }, 50);
      }
    };

    setModalVisible(propVisible ?? false);

    return (() => {
      window.clearTimeout(timerId);
    });
  }, [ propVisible ]);

  useEffect(() => {
    setInput(propInput || '');
  }, [ propInput, propVisible ]);


  const toggleCheckbox = () => {
    setChecked(!checked);
  };

  const updatePrompt = (e: React.ChangeEvent<HTMLInputElement>) => {
    setInput(e.target.value);
  };

  const onCancel = () => {
    onDismiss?.(false, false, '');
  };

  const onAccept = () => {
    onDismiss?.(true, checked, input);
    return;
  };

  useEffect(() => {
    const onKeyUp = (evt: KeyboardEvent) => {
      if (evt.code === 'Escape') {
        onDismiss?.(false, false, '');
        return;
      }
    };

    const onFocus = () => {
      // this is a focus trap
      if (!dialogRef.current) { return; } 
      dialogRef.current.focus();
    };

    if (propVisible) {
      dismissOthers(onDismiss);
      addDismissal(onDismiss);
      window.addEventListener('keyup', onKeyUp);
      modalLayer.addEventListener('focus', onFocus);
    } else {
      removeDismissal(onDismiss);
      window.removeEventListener('keyup', onKeyUp);
      modalLayer.removeEventListener('focus', onFocus);
    }

    return () => {
      removeDismissal(onDismiss);
      window.removeEventListener('keyup', onKeyUp);
      modalLayer.removeEventListener('focus', onFocus);
    };
  }, [ propVisible, onDismiss, dialogRef ]);

  const onRef = useCallback((el: HTMLElement | null) => {
    el?.focus();
  }, []);
   
  // either return no element, so nothing is added to DOM,
  // or return a portal to the element using the modal-layer
  return !rendered ?
    null
    :
    ReactDOM.createPortal(
      <div 
        className={ `modal-dialog${rendered ? ' visible' : ''}` } 
        role="dialog"
        tabIndex={ 0 } 
        aria-label={ title }
        aria-modal
        ref={ dialogRef }
      >
        <div className="rstudio-modal modal-content">
          <div className="modal-header">
            <h4 className="modal-title">{ title }</h4>
          </div>
          <div 
            className="modal-body"
            style = { { ...maxHeight && { maxHeight } } }
          >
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
                    onKeyDown={ (evt: React.KeyboardEvent<HTMLInputElement>) => {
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
            { actions ? actions : null }
            { cancellable && (
              <button
                id="modalCancelBtn"
                className="btn btn-default"
                data-dismiss="modal"
                onClick={ onCancel }
                { ...(autoFocus && disableDismiss) && { 
                  ref: onRef
                } }
              >
                { cancelText }
              </button>
            ) }
            <button 
              id="modalOkBtn" 
              className={ `btn btn-primary${ disableDismiss ? ' disabled' : ''}` } 
              disabled={ disableDismiss }
              onClick={ onAccept }
              { ...(autoFocus && !disableDismiss) && { 
                ref: onRef 
              } }
            >
              { acceptText || 'Close' }
            </button>
          </div>
        </div>
        <div 
          id="focus-trap-end"
          className="visually-hidden"
          tabIndex={ 0 }
          onFocus={ () => { 
            // this is a focus trap
            if (!dialogRef.current) { return; } 
            dialogRef.current.focus();
          } }
        />
      </div>,
      modalLayer
    );
}
