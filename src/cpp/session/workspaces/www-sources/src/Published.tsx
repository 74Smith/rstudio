/*
 * Published.tsx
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

interface IPublishedProps {
   kind: string;
   enable: boolean;
   record: IPublishRecord;
}

export default class Published extends React.Component <IPublishedProps, {}> {
  constructor(props: any) {
     super(props);
  }

  public render() {
    const record = this.props.record;

    const recordTitle = this.props.enable ? (
      <a className="itemTitle" href={record.edit_url}>{record.name}</a>
    ): (
      <span className="itemTitle" title={record.name}>{record.name}</span>
    );

    return (
      <div className="listItem">

        <div className="itemImage pub{this.props.kind}" />

        <div className="itemDetails">
          <div className="itemHeader">
            {recordTitle}      
          </div>
        </div>

        <div className="itemMeta">
          <div className="itemInfo">
            <span className="chunk">
              <span className="label">Last Published:</span>
              {record.when_formatted}
            </span>
          </div>
        </div>
      </div>
    );
  }
}
