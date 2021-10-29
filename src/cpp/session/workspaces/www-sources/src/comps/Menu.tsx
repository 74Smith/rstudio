import React, { 
  useEffect,
  useState,
  useRef
} from 'react';
import ReactDOM from 'react-dom';
import './Menu.css';

const menuLayer = document.createElement('div');
menuLayer.className = 'menu-layer';
document.body.appendChild(menuLayer);

const setLayerVisible = (show = true) => {
  menuLayer.classList.toggle('visible', show);
};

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

export default function FloatingMenu({
  nodeRef,
  className,
  children,
  visible = false,
  onSetActive,
  onDismiss,
  active: propsActive,
  modal = true
}: IMenuProps): JSX.Element {

  const [ menuVisible, setMenuVisible ] = useState(visible);
  const [ active, setActive ] = useState(propsActive || '');
  const [ pos, setPos ] = useState([ 0, 0 ]);

  const mainRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    const noVisibility = () => {
      onDismiss?.(active);
      setMenuVisible(false);
      setLayerVisible(false);
    };

    const onKeyUp = (evt: KeyboardEvent) => {
      if (evt.key === 'Escape') {
        noVisibility();
      }
    };

    const onClick = (evt: MouseEvent) => {
      if (evt.target === menuLayer) {
        noVisibility();
      }
    };

    const onResize = () => {
      setPos(reposition(nodeRef, mainRef));
    };

    if (menuVisible) {
      window.addEventListener('keyup', onKeyUp);
      window.addEventListener('resize', onResize);
      menuLayer.addEventListener('click', onClick);
    } else {
      window.removeEventListener('keyup', onKeyUp);
      window.removeEventListener('resize', onResize);
      menuLayer.removeEventListener('click', onClick);
    }

    setLayerVisible(menuVisible);
    setPos(reposition(nodeRef, mainRef));

    return () => {
      window.removeEventListener('keyup', onKeyUp);
      window.removeEventListener('resize', onResize);
      menuLayer.removeEventListener('click', onClick);
    };

  }, [ menuVisible, active, onDismiss, nodeRef, mainRef ]);

  useEffect(() => {
    setMenuVisible(visible);
  }, [ visible ]);

  useEffect(() => {
    setActive(propsActive || '');
  }, [ propsActive ]);
  
  useEffect(() => {
    menuLayer.classList.toggle('modal', modal);
  }, [ modal ]);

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

  return ReactDOM.createPortal(
    <div
      style={ { left: `${pos[0]}px`, top: `${pos[1]}px` } }
      className={ `floating-menu${menuVisible ? ' menu-visible' : ''}` }
      ref={ mainRef }
    >
      <ul
        className={ className }
        role="menu"
        aria-expanded={ menuVisible }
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
    </div>,
    menuLayer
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
    className={ `${className ? className + ' ' : ''}${active ? 'active' : ''}` }
    { ...{ ...onClick && { onClick } } }
    { ...props }
  > 
    { children } 
  </li>;
}

export { MenuItem };
