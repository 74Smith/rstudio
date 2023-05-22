/*
 * WorkbenchIcon.tsx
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

import React from 'react';

import fcPositIcon from '../images/posit-icon-fullcolor.svg';
import wbLogo from '../images/logo-workbench-unstyled.svg';

export default function WorkbenchIcon(): JSX.Element {
  return (
    <div className="productLogo" style={ { height: '2em', display: 'flex', alignItems: 'stretch' } } >
      <img src={ fcPositIcon } role="presentation"/>
      <svg style= { { fill: 'var(--grey6)' } } viewBox="180 0 1632 190" role="presentation">
        <use { ...{ alt: '' } } href={ `${wbLogo}#posit-title` }></use>
        <use { ...{ alt: '' } } href={ `${wbLogo}#workbench-title` }></use>
      </svg>
    </div>
  );
}
