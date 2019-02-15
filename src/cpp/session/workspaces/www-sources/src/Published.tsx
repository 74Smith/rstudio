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
      return (
        <tr>
          <td><img src={"images/published-" + this.props.kind + ".png"} /></td>
          <td title={record.name}>
            <div className="project-path-display">
              {this.props.enable && 
                 <a title={record.name} href={record.edit_url}>{record.name}</a>
              }
              {!this.props.enable && 
                 <span title={record.name}>{record.name}</span>
              }
            </div>
          </td>
          <td title="{record.appPath}">
            <div className="project-path-display">
              {record.path_formatted}
            </div>
          </td>
          <td>{record.when_formatted}</td>
          <td>
            {this.props.enable && 
               <a href={record.url} target="_blank">
                <img src="images/openInNewWindow.png"/ >
               </a>
            }
          </td>
        </tr>);
   }
}
