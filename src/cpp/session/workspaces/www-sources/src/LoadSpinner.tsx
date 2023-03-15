/*
 * LoadSpinner.tsx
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
import './index.css';
import spinner from './images/spinner.gif';

class LoadSpinner extends React.Component {

  public render() {
    return (
      <div className="loading">
        <img role="progressbar" src={ spinner } className="spinner" />
        <p>Loading</p>
      </div>
    );
  }
}

export default LoadSpinner;
