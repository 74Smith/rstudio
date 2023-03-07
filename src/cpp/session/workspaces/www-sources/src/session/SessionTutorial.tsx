/*
 * SessionTutorial.tsx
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

export default class Session extends React.Component {

  public render() {
    return (
      <div aria-hidden="true">
        <div className="listItem navigable">
          <div className="itemImage flex-center" style = { { 
            backgroundColor: 'var(--primary)',
            borderRadius: '100%',
            fontSize: '20pt',
            fontWeight: 900
          } }
          >
            <span className="bi bi-plus" style={ {
              color: 'var(--primary-fg)'
            } }/>
          </div>
          <div className="itemDetails">

            <div className="itemHeader">
              <span className="itemTitle">New Session</span>
            </div>

            <div className="itemMeta">
              <div className="itemInfo">
                <span className="chunk">
                  Create a new session
                </span>
              </div>

            </div>

          </div>
        </div>
      </div>
    );
  }
}
