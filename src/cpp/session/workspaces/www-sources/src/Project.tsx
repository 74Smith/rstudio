/*
 * Project.tsx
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

import {IRecentProject} from './client/Interface';
import * as React from 'react';
import {getTruncatedString} from './utils';

interface IProjectProps {
   project: IRecentProject;
   onNavigate: () => void;
}

export default class Session extends React.Component <IProjectProps> {
   constructor(props: IProjectProps) {
      super(props);
      this.navigate = this.navigate.bind(this);
   }

   public render() {
      const project = this.props.project;
      const truncName = getTruncatedString(project.name);
      const projectIcon = project.is_shared ? "projectSharedIcon" : "projectIcon";

      return (
         <div role="listitem" aria-label={project.name} className="listItem small navigable" onClick={this.navigate}>
            <div className={"projectListIcon " + `itemImage ${projectIcon} miniIcon`} />

            <div className="itemDetails">
               <div className="itemHeader">
                  <a className="itemTitleSmall" href="#" data-project-id={project.id} title={project.path}>{truncName}</a>
               </div>

               <div className="itemMeta">
                  <div className="itemInfo">
                     <span className="chunk">{getTruncatedString(project.formatted.get("path") as string)}</span>
                     <span className="chunk">
                        <span className="label">Owner: {project.owner}</span>
                     </span>
                  </div>
                  <div className="itemInfo">
                     <span className="chunk">
                        <span className="label">Last used: {project.formatted.get("last_used")}</span>
                     </span>
                  </div>
               </div>

            </div>
         </div>
      );
   }

   public navigate() {
      this.props.onNavigate();
   }
}
