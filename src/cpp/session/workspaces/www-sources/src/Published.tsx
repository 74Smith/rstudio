/*
 * Published.tsx
 *
 * Copyright (C) 2021 by RStudio, PBC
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

import {IPublishRecord} from './client/Interface';
import * as React from 'react';

interface IPublishedProps {
   kind: string;
   enable: boolean;
   record: IPublishRecord;
}

export default class Published extends React.Component<IPublishedProps> {
   constructor(props: IPublishedProps) {
      super(props);
   }

   public render() {
      const record = this.props.record;
      const truncName = record.name.substring(0, Math.min(record.name.length, 20));

      const recordTitle = this.props.enable ? (
         <a className="itemTitleSmall" href="#">{truncName}</a>
      ) : (
         <span className="itemTitleSmall" title={record.name}>{truncName}</span>
      );

      const navigate = this.props.enable ?
         (e: React.MouseEvent<HTMLDivElement>) => {
            window.location.href = record.edit_url;
            e.stopPropagation();
         } : () => null;

      const navClass = this.props.enable ? "navigable" : null;

      return (
         <div role="listitem" aria-label={record.name} className={`listItem ${navClass}`} onClick={navigate}>
            <div className="itemDetails">
               <div className="itemHeader">
                  {recordTitle}
               </div>
               <div className="itemMeta">
                  <div className="itemInfo">
                     <span className="chunk">
                        <span className="label">Last Published: {record.formatted.get("when")}</span>
                     </span>
                  </div>
               </div>
            </div>
         </div>
      );
   }
}
