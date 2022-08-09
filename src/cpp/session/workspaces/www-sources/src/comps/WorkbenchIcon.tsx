import React from 'react';

import fcPositIcon from '../images/posit-icon-fullcolor.svg';
import wbLogo from '../images/logo-workbench-unstyled.svg';

export default function WorkbenchIcon(): JSX.Element {
  return (
    <div className="productLogo" style={ { height: '2em', display: 'flex', alignItems: 'stretch' } } >
      <img src={ fcPositIcon }/>
      <svg style= { { fill: 'var(--grey6)' } } viewBox="180 0 1632 190">
        <use href={ `${wbLogo}#posit-title` }></use>
        <use href={ `${wbLogo}#workbench-title` }></use>
      </svg>
    </div>
  );
}
