/*
 * ProjectTutorial.tsx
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

import * as React from 'react';

export default class ProjectTutorial extends React.Component {
   public render() {
      return (
         <div className="listItem small navigable">
            <div className={"projectListItem " + `itemImage projectIcon miniIcon`} />

            <div className="itemDetails">
               <div className="itemHeader">
                  <p className="itemTitleSmall" data-project-id="{project.id}">Open a new project</p>
               </div>

            </div>
         </div>
      );
   }
}
