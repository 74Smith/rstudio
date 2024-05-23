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

// create a focus trap for people who tab into the document
// from outside of it. Focus will be automatically forwarded
// to the modalLayer, which forwards focus to any dialog
const focusTrap = document.createElement('div');
focusTrap.style.position = 'fixed';
focusTrap.className = 'visually-hidden';
focusTrap.tabIndex = 0;
focusTrap.addEventListener('focus', () => {
  const dialogEls = document.querySelectorAll('.modal-dialog.visible');
  const dialogEl = Array.from(dialogEls.values()).at(-1);
  if (!dialogEl) { return; }

  // attempt to focus an element with tabindex >= 0
  findFocus(dialogEl as HTMLElement, document.activeElement as HTMLElement, false);
});

const appLayer = document.getElementById('app') as HTMLDivElement | undefined;

function changeModalsVisible() {
  const show = !!document.querySelectorAll('.rstudio-modal.modal-layer').length;
  appLayer?.setAttribute('aria-hidden', `${show}`);
  if (show) { 
    document.body.prepend(focusTrap);
    appLayer?.setAttribute('inert', ''); 
  } else { 
    focusTrap.remove();
    appLayer?.removeAttribute('inert'); 
  }
}

// recursively attempt to find focus by iterating through leaf children
// until focus changes (but don't try to focus tabindex=-1 nodes)
function findFocus(parentEl: HTMLElement, focusedElement: HTMLElement | null, reversed = true): boolean {
  const children = Array.from(parentEl.children) as HTMLElement[];
  if (reversed) { children.reverse(); }
  for (const child of children) {
    if (child.dataset['focusTrap']) { continue; }

    // first attempt to focus the current child, which might have
    // tabindex set on it
    if (child.tabIndex >= 0) {
      child.focus();
    }
    if (document.activeElement !== focusedElement) { return true; }

    // otherwise proceed into child nodes
    if (child.children.length) {
      if (findFocus(child, focusedElement, reversed)) { return true; }
    }
  }
  return false;
}

const LAYERS: HTMLDivElement[] = [];
async function pushLayer(layer: HTMLDivElement) {
  LAYERS.push(layer);
  for (const layer of LAYERS.slice(0, -1)) {
    layer.setAttribute('inert', '');
    const evaluated = getComputedStyle(layer);

    const from = { opacity: evaluated.getPropertyValue('opacity') };
    const to = { opacity: 0.2 };

    const anim = layer.animate?.([
      { offset: 0, ...from },
      { offset: 0.1, ...from },
      { offset: 0.9, ...to },
      { offset: 1, ...to }
    ], { easing, duration: 200, fill: 'forwards' });
    if (!anim) { return; }
    await anim.finished;
    if (!anim) { return; }
    anim.commitStyles();
    anim.cancel();
  }
}

async function removeLayer(layer: HTMLDivElement | null) {
  if (!layer) { return; }
  const index = LAYERS.findIndex(el => el === layer);
  if (index === -1) { return; }
  LAYERS.splice(index, 1);
  const lastLayer = LAYERS.at(-1);
  if (!lastLayer) { return; } 
  lastLayer.removeAttribute('inert');
  const evaluated = getComputedStyle(lastLayer);

  const from = { opacity: evaluated.getPropertyValue('opacity') };
  const to = { opacity: 1 };

  const anim = lastLayer.animate?.([
    { offset: 0, ...from },
    { offset: 0.1, ...from },
    { offset: 0.9, ...to },
    { offset: 1, ...to }
  ], { easing, duration: 200, fill: 'forwards' });
  if (!anim) { return; }
  await anim.finished;
  anim.commitStyles();
  anim.cancel();
}

export interface IModalProps {
  title?: string;
  checkbox?: string;
  contents?: string;
  prompt?: string;
  input?: string;
  cancellable?: boolean;
  cancelText?: string;
  acceptText?: string;
  onDismiss?: (accepted: boolean, checked: boolean, input: string, escaped: boolean) => void;
  disableDismiss?: boolean;
  visible?: boolean;
  children?: React.ReactNode;
  maxHeight?: string;
  actions?: React.ReactNode;
  autoFocus?: boolean
}

const easing = 'cubic-bezier(0.17, 0.57, 0.43, 1)';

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
  const [ openerEl, setOpenerEl ] = useState<HTMLElement | null>();

  const [ rendered, setRendered ] = useState(propVisible ?? false);

  const dialogRef = createRef<HTMLDivElement>();
  const modalLayer = createRef<HTMLDivElement>();

  // it is really important that the only thing triggering
  // this effect is the external visibility property, and
  // no other dependencies, and also that it's first
  useEffect(() => {
    if (propVisible) {
      setOpenerEl(document.activeElement as HTMLElement);
    }
  }, [ propVisible ]);

  useEffect(() => {
    let timerId = -1;

    if (!rendered) {
      openerEl?.focus();
    } else {
      timerId = window.setTimeout(() => {
        inputRef.current?.select();
      }, 50);
    }

    return (() => {
      window.clearTimeout(timerId);
    });
  }, [ rendered, openerEl ]);

  useEffect(() => {
    const setModalVisible = (show = true) => {
      if (show) {
        setRendered(true);
      }

      if (!modalLayer.current) { return; }
      const evaluated = getComputedStyle(modalLayer.current);

      const from = {
        opacity: evaluated.getPropertyValue('opacity'),
        transform: evaluated.getPropertyValue('transform')
      };
      const to = {
        opacity: show ? 1 : 0,
        transform: `translate3d(0, ${show ? 0 : -10}px, 0)`
      };

      const anim = modalLayer.current?.animate?.([
        { offset: 0, ...from },
        { offset: 0.1, ...from },
        { offset: 0.9, ...to },
        { offset: 1, ...to }
      ], { easing, duration: 200, fill: 'forwards' });

      if (!anim) { setRendered(show); return; }

      anim.addEventListener('finish', () => {
        anim.commitStyles();
        anim.cancel();
        setRendered(show);
        changeModalsVisible();
      });
    };

    setModalVisible(propVisible ?? false);

    const modalLayerEl = modalLayer.current;
    if (modalLayerEl && propVisible) { pushLayer(modalLayerEl); }
    if (modalLayerEl && !propVisible) { removeLayer(modalLayerEl); }

    return (() => { removeLayer(modalLayerEl); });
  }, [ propVisible, modalLayer ]);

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
    onDismiss?.(false, false, '', false);
  };

  const onAccept = () => {
    onDismiss?.(true, checked, input, false);
    return;
  };

  useEffect(() => {
    const onKeyUp = (evt: KeyboardEvent) => {
      if (evt.code !== 'Escape') { return; }
      if (LAYERS.at(-1) !== modalLayer.current) { return; }
      onDismiss?.(false, false, '', true);
    };

    const onFocus = () => {
      // this is a focus trap
      if (!dialogRef.current) { return; } 
      // store current active el and attempt to focus children backwards
      // until the active el has changed to something else
      const activeElement = document.activeElement as HTMLElement;
      findFocus(dialogRef.current, activeElement);
    };

    const dialogEl = dialogRef.current;

    if (propVisible) {
      window.addEventListener('keyup', onKeyUp);
      dialogEl?.addEventListener('focus', onFocus);
    } else {
      window.removeEventListener('keyup', onKeyUp);
      dialogEl?.removeEventListener('focus', onFocus);
    }

    return () => {
      window.removeEventListener('keyup', onKeyUp);
      dialogEl?.removeEventListener('focus', onFocus);
    };
  }, [ propVisible, onDismiss, dialogRef, modalLayer ]);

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
        className="rstudio-modal modal-layer visible"
        tabIndex={ 0 }
        ref={ modalLayer }
      >
        <div 
          className="modal-dialog visible"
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
                  <div id="modalInputLabel">{ prompt }</div>
                  <div className="input-group">
                    <input
                      className="form-control"
                      type="text"
                      ref={ inputRef }
                      name="prompt"
                      aria-labelledby="modalInputLabel"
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
            data-focus-trap
            tabIndex={ 0 }
            onFocus={ () => { 
              // this is a focus trap
              if (!dialogRef.current) { return; } 
              const activeElement = document.activeElement as HTMLElement;
              findFocus(dialogRef.current, activeElement, false);
            } }
          />
        </div>
      </div>,
      document.body
    );
}
