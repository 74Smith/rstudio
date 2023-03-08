/*
 * Menu.tsx
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

import React, { 
  useEffect,
  useState,
  useRef
} from 'react';
import ReactDOM from 'react-dom';
import './Menu.css';

export interface IMenuProps {
  nodeRef: React.RefObject<HTMLElement>;
  className?: string;
  visible?: boolean;
  children?: React.ReactElement<IMenuItemProps> | React.ReactElement<IMenuItemProps>[];
  onSetActive?: (index: string) => void;
  onDismiss?: (active: string) => void;
  active?: string;
  modal?: boolean;
}

const reposition = (nodeRef: React.RefObject<HTMLElement>, mainRef: React.RefObject<HTMLDivElement>): [ x: number, y: number ] => {
  if (nodeRef.current && mainRef.current) {
    const { x, y, height }= nodeRef.current.getBoundingClientRect();
    const { width } = mainRef.current.getBoundingClientRect();
    return [ Math.min(x, document.body.offsetWidth - width - 4), y + height ];
  }
  return [ 0, 0 ];
};


let openerEl: HTMLElement | null = null;

export default function FloatingMenu({
  nodeRef,
  className,
  children,
  visible: propsVisible = false,
  onSetActive,
  onDismiss,
  active: propsActive,
  modal = true
}: IMenuProps): JSX.Element | null {

  const [ menuVisible, setMenuVisible ] = useState(false);
  const [ active, setActive ] = useState(propsActive || '');
  const [ pos, setPos ] = useState([ 0, 0 ]);

  const mainRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (!mainRef.current || !nodeRef.current) { return; }

    const noVisibility = () => {
      onDismiss?.(active);
      setMenuVisible(false);
      openerEl?.focus();
    };

    const onKeyUp = (evt: KeyboardEvent) => {
      if (evt.key === 'Escape') {
        noVisibility();
      }
    };

    const onResize = () => {
      setPos(reposition(nodeRef, mainRef));
    };

    if (propsVisible) {
      openerEl = document.activeElement as HTMLElement;
      window.addEventListener('keyup', onKeyUp);
      window.addEventListener('resize', onResize);
    } else {
      window.removeEventListener('keyup', onKeyUp);
      window.removeEventListener('resize', onResize);
    }

    setPos(reposition(nodeRef, mainRef));
    setMenuVisible(propsVisible);

    return () => {
      window.removeEventListener('keyup', onKeyUp);
      window.removeEventListener('resize', onResize);
    };

  }, [ propsVisible, active, onDismiss, nodeRef, mainRef ]);

  useEffect(() => {
    setActive(propsActive || '');
  }, [ propsActive ]);

  const handleOnClick = () => {
    onDismiss?.(active);
    setMenuVisible(false);
  };

  const handleOnSelect = (
    index: string,
    onClick?: (evt: React.MouseEvent) => void
  ): (evt: React.MouseEvent) => void => {
    return (evt: React.MouseEvent) => {
      evt.stopPropagation();
      onClick?.(evt);
      setActive(index);
      onSetActive?.(index);
    };
  };

  return !propsVisible ? null : ReactDOM.createPortal(
    <div 
      className={ `menu-layer visible${ modal ? ' modal' : ''}` }
      onClick={ handleOnClick }
    >
      <div
        style={ { left: `${pos[0]}px`, top: `${pos[1]}px` } }
        className={ `floating-menu${menuVisible ? ' menu-visible' : ''}` }
        ref={ mainRef }
      >
        <ul
          className={ className }
          role="menu"
        >
          {
            children ? React.Children.map(children, child => {
              const isActive = child.props.index === active;
              return React.cloneElement(child, { 
                ...child.props,
                className: `menu-item${child.props.className ? ' ' + child.props.className : ''}`,
                active: isActive,
                onClick: handleOnSelect(child.props.index, child.props.onClick)
              });
            }) : null 
          }
        </ul>
      </div>
    </div>,
    document.body
  );
}

export interface IMenuItemProps extends React.HTMLAttributes<HTMLLIElement> {
  index: string;
  active?: boolean;
  children?: React.ReactNode;
  onClick?: (evt: React.MouseEvent) => void;
  className?: string;
}

function MenuItem({ 
  children,
  onClick,
  active = false,
  className,
  ...props 
}: IMenuItemProps): JSX.Element {
  return <li 
    role="presentation"
    className={ `${className ? className + ' ' : ''}${active ? 'active' : ''}` }
    { ...{ ...onClick && { onClick } } }
    { ...props }
  > 
    { children } 
  </li>;
}

export { MenuItem };
