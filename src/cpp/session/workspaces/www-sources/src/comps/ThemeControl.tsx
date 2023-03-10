/*
 * ThemeControl.tsx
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

import React, { 
  useState,
  useRef
} from 'react';
import FloatingMenu, { MenuItem } from './Menu';
import './ThemeControl.css';

interface ThemeDefinition {
  [key: string]: { title: string, className: string, icon: string }
}
const themes: ThemeDefinition = {
  default: { title: 'Light', className: '', icon: 'bi-sun' },
  darkMode: { title: 'Dark', className: 'dark-mode', icon: 'bi-moon' },
  posit: { title: 'Posit', className: 'dark-mode-posit', icon: 'bi-icon-posit' },
  highContrast: { title: 'High Contrast', className: 'high-contrast', icon: 'bi-eyeglasses' }
};

let currentTheme = 'default';

const setCurrentTheme = (newTheme: string, doNotStore = false) => {
  if (!(newTheme in themes)) {
    return;
  }

  if (currentTheme !== newTheme) {
    const oldThemeObject = themes[currentTheme];
    const newThemeObject = themes[newTheme];
    if (oldThemeObject.className) {
      document.body.classList.remove(oldThemeObject.className);
    }
    if (newThemeObject.className) {
      document.body.classList.add(newThemeObject.className);
    }
    if (!doNotStore) {
      window.localStorage.setItem('theme', newTheme);
    }
  }
  currentTheme = newTheme;
};

export { setCurrentTheme };

export default function ThemeControl(): JSX.Element {

  const [ menuVisible, setMenuVisible ] = useState(false);
  const [ theme, setTheme ] = useState(currentTheme);

  const divRef = useRef<HTMLDivElement>(null);

  const onSelectTheme = (keyName: string): (evt: React.MouseEvent<HTMLButtonElement>) => void => {
    return (evt: React.MouseEvent<HTMLButtonElement>) => {
      evt.stopPropagation();
      setCurrentTheme(keyName);
      setTheme(keyName);
    };
  };

  const handleOnDismiss = () => {
    setMenuVisible(false);
  };

  const onKeyup = (evt: React.KeyboardEvent) => {
    if (evt.key === 'Enter' || evt.key === ' ') {
      setMenuVisible(true);
    }
  };

  return (
    <div
      className={ `round-icon-button bi bi-droplet dropdown${menuVisible ? ' menu-visible' : ''}` }
      onClick={ () => { setMenuVisible(!menuVisible); } }
      onKeyUp={ onKeyup }
      aria-label="theme control"
      role="button"
      aria-haspopup="menu"
      aria-expanded={ menuVisible ? menuVisible : undefined }
      tabIndex={ 0 }
      ref={ divRef }
    >
      { !menuVisible ? null :
        <FloatingMenu
          className="theme-control"
          visible={ menuVisible }
          nodeRef={ divRef }
          active={ theme }
          modal
          onDismiss={ handleOnDismiss }
        >
          { Object.keys(themes).map(keyName => {
            const active = keyName === theme;
            return <MenuItem
              key={ keyName }
              index={ keyName }
            >
              <button
                className={ `btn btn-default ${themes[keyName].icon}` }
                onClick={ onSelectTheme(keyName) }
                role="menuitemradio"
                aria-checked={ active }
                aria-label={ `${themes[keyName].title} Theme` }
                { ...{ ...(active && menuVisible) && { 
                  ref: el => { window.setTimeout(() => { el?.focus(); }); } 
                } } }
              >
                <span>{ ` ${themes[keyName].title}` }</span>
              </button>
            </MenuItem>;
          }) }
        </FloatingMenu>
      }
    </div>
  );
}
