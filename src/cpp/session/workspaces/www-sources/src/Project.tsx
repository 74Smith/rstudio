/*
 * Project.tsx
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

interface IProjectProps {
   project: IRecentProject;
   onNavigate: () => void;
}

export default class Session extends React.Component <IProjectProps, {}> {
   constructor(props: any) {
      super(props);
      this.navigate = this.navigate.bind(this);
   }

   public render() {
      const project = this.props.project;
      return (
         <tr>
           <td>
             { project.is_shared && <img src="images/shareProject.png" /> }
             { !project.is_shared && project.id && <img src="images/iconRproject.png" className="projectIcon" /> } 
             { !project.is_shared && !project.id && <img src="images/job-icon.png" />}
           </td>
           <td title={project.name}>
             <div className="project-path-display">
               { project.url && 
                  <a href={project.url} 
                     data-project-id={project.id} 
                     className="project-link">{project.name}</a> }
               { !project.url &&
                 <a href="#" onClick={this.navigate}
                    data-project-id="{project.id}" className="project-link">{project.name}</a> }
             </div>
           </td>
           <td title={project.path}>
             <div className="project-path-display">{project.path_formatted}</div>
           </td>
           <td title={project.last_used_formatted}>
             <div className="last-used-display">
               {!!project.last_used_today && <span className="visible-lg-inline">Today, </span> }
               { project.last_used_formatted}</div>
           </td>
           <td title={project.owner}>
             <div className="username-display">{project.owner}</div>
           </td>
         </tr>
      );
   }

   public navigate() {
      this.props.onNavigate();
   }
}
