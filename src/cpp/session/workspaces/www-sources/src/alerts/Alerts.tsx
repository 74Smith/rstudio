/*
 * Alerts.tsx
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

import React, { RefObject } from 'react';
import { CSSTransition } from 'react-transition-group';
import { useEffect, useState, useRef } from 'react';
import './Alerts.css';

export type AlertType = 'info' | 'warn' | 'error';

export interface IAlertProps {
   children?: React.ReactNode;
   actions?: React.ReactNode;
   title?: string;
   description?: string;
   details?: string;
   onDismiss?: (hash: string) => void;
   dismissText?: string;
   type?: AlertType;
   hideCancel?: boolean;
}

const alerts = new Map<string, IAlertProps>();
const alertOrder = new Array<string>();

export function dismissAlert(hash: string) {
  // run the dismissal hook for the individual alert first
  dismissals.get(hash)?.();
  dismissals.delete(hash);

  // update the visuals after 500ms of transition time
  setTimeout(() => {
    alerts.delete(hash);
    const ind = alertOrder.findIndex(key => key === hash);
    if (ind > -1) {
      alertOrder.splice(ind, 1);
    }

    // update the state of any rendered Alert stacks
    refreshAll();
  }, 500);
}

export function alertIsVisible(hash: string) {
  return alertOrder.includes(hash);
}

/* CSSTransition updates */
const heightZero = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current) return;
  ref.current.style.height = '0';
};
const heightToContent = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current) return;
  ref.current.style.height = `${(ref.current.children[0] as HTMLDivElement).offsetHeight}px`;
};
const heightUnset = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current) return;
  ref.current.style.height = '';
};

interface IAlertPropsInternal extends IAlertProps {
   hash: string;
}

const dismissals = new Map<string, () => void>();

function Alert({ 
  children,
  actions,
  title,
  description,
  details,
  hash,
  onDismiss,
  hideCancel = false,
  type = 'warn',
  dismissText = 'Dismiss'
}: IAlertPropsInternal): JSX.Element {

  const [ show, setShow ] = useState(true);
  const [ expanded, setExpanded ] = useState(false);

  const alertRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    const dismissal = () => {
      setShow(false);
    };

    dismissals.set(hash, dismissal);

    return () => {
      dismissals.delete(hash);
    };
  }, [ hash ]);

  return (
    <CSSTransition
      in={ show }
      appear
      nodeRef={ alertRef }
      timeout={ 500 }
      unmountOnExit={ true }
      onEnter={ ()=>heightZero(alertRef) }
      onEntering={ ()=>heightToContent(alertRef) }
      onEntered={ ()=>heightUnset(alertRef) }
      onExit={ ()=>heightToContent(alertRef) }
      onExiting={ ()=>heightZero(alertRef) }
    >
      <div className={ `alert ${type}` } data-hash={ hash } ref={ alertRef }>
        <div>
          { title ? 
            <div className="alert-title">{ title }</div> 
            :
            null 
          }
          { description ? 
            <div className="alert-description">
              {
                description.split('\n').map((text, ind) => <p key={ ind }>{ text }</p>)
              }
            </div> 
            : 
            null 
          }
          { details ?
            <>
              <button
                className={ `alert-details-button ${expanded ? 'expanded' : ''}` }
                onClick={ () => { setExpanded(!expanded); } }
                aria-controls={ `details-${hash}` }
                aria-expanded={ expanded }
              >
                { expanded ? 'Hide' : 'Show' } Details
              </button>
              <div 
                className={ `alert-details ${expanded ? 'expanded' : ''}` }
                aria-hidden={ !expanded }
              >
                <div  
                  id={ `details-${hash}` } 
                  className="alert-details-content"
                >
                  { details }
                </div>
              </div>
            </>
            :
            null
          }
          { children }
          <div className="bottom-bar">
            { actions ? actions : null }
            { hideCancel ? null :
              <button 
                className="dismiss btn-primary"
                onClick={ () => {
                  dismissAlert(hash);
                  onDismiss?.(hash);
                } }
              >
                { dismissText }
              </button>
            }
          </div>
        </div>
      </div>
    </CSSTransition>
  );
}

const hooks = new Set<() => void>();

export function Alerts(): JSX.Element {

  const layerRef = useRef<HTMLDivElement>(null);
  const [ alertOrderInternal, setAlertOrderInternal ] = useState<Array<string>>([]);

  useEffect(() => {
    const hook = () => {
      setAlertOrderInternal(alertOrder.slice());
    };

    hooks.add(hook);

    return () => {
      hooks.delete(hook);
    };
  }, []);

  return (
    <div className="alerts-layer" ref={ layerRef }>
      { alertOrderInternal.map(hash => {
        const value = alerts.get(hash);
        return (
          <Alert
            key={ hash }
            hash={ hash }
            { ...value }
          />
        );
      }) }
    </div>
  );
}

export default function alert(props: IAlertProps, id = ''): string {
  let hash = id;
  if (!hash) {
    for (let a = 0; a < 12; a++) {
      hash += Math.floor(Math.random() * 255)
        .toString(16)
        .padStart(2, '0')
        .toUpperCase();
    }
  }
  alerts.set(hash, props);
  if (!alertOrder.includes(hash)) {
    alertOrder.push(hash);
  }
  refreshAll();
  return hash;
}

function alertInternal(title: string, description: string, type: AlertType, onDismiss?: (hash: string) => void): Promise<string> {
  return new Promise(resolve => {
    alert({
      title,
      description,
      type,
      onDismiss: hash => {
        onDismiss?.(hash);
        resolve(hash);
      }
    });
  });
}

export function refreshAll() {
  hooks.forEach(fn => fn());
}

export function info(title: string, description: string, onDismiss?: (hash: string) => void): Promise<string> {
  return alertInternal(title, description, 'info', onDismiss);
}

export function warn(title: string, description: string, onDismiss?: (hash: string) => void): Promise<string> {
  return alertInternal(title, description, 'warn', onDismiss);
}

export function error(title: string, description: string, onDismiss?: (hash: string) => void): Promise<string> {
  return alertInternal(title, description, 'error', onDismiss);
}
