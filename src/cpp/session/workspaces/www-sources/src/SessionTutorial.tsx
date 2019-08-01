/*
 * Session.tsx
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import * as React from 'react';

export default class Session extends React.Component {

  public render() {
    return (
      <div>
        <div className="listItem navigable">
          <div className="itemImage rstudio" />
          <div className="itemDetails">

            <div className="itemHeader">
              <a className="itemTitle" href="#">New Session</a>
            </div>

            <div className="itemMeta">
              <div className="itemInfo">
                <span className="chunk">
                  Click here to start your first session
                </span>
              </div>

              <div className="itemInfo">
                <span className="chunk">[~/session_path]</span>
                <span className="chunk uppercased">
                  <span className="label">created: no</span>
                </span>
              </div>
            </div>

          </div>
        </div>
      </div>
    );
  }
}
