/*
 * Project.tsx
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

import { IRecentProject } from './client/Interface';
import React from 'react';
import { getTruncatedString } from './utils';

import { getWorkbenchIcon } from 'client/Workbenches';

interface IProjectProps {
   project: IRecentProject;
   onNavigate: () => void;
}

export default class Project extends React.Component <IProjectProps> {
  constructor(props: IProjectProps) {
    super(props);
    this.navigate = this.navigate.bind(this);
  }

  getProjectEditor(project: IRecentProject) {
    let editorName = project.last_editor;
    if (!editorName && project.editors && project.editors.length > 1)
       editorName = project.editors[0];
    return editorName;
  }

  getWorkbenchIcons(project: IRecentProject) {
    const icons: React.ReactElement[] = [];
    const projEditor = this.getProjectEditor(project);
    icons.push(getWorkbenchIcon(projEditor, "project", project.id, true));
    if (project.editors) {
      for (const editor of project.editors) {
        if (editor !== projEditor) {
          icons.push(getWorkbenchIcon(editor, "project", project.id, true));
        }
      }
    }
    return icons;
  }

  public render() {
    const project = this.props.project;
    let truncName = getTruncatedString(project.name);
    if (project.workspace)
      truncName += " (workspace)";
    const truncDisplayName = getTruncatedString(project.display_name);
    const projectName = truncDisplayName.length > 0 ? truncDisplayName : truncName;
    // TODO: should have a shared version for each editor and modify the icon
    //const projectIcon = project.is_shared ? 'projectSharedIcon' : 'projectIcon';
    const icons = this.getWorkbenchIcons(project, "project", project.id);
    
    return (
      <div role="listitem" aria-label={ project.name } className="listItem projectListItem small navigable" onClick={ this.navigate }>
        <div className={ 'projectListIcon ' + `itemImage miniIcon` } />

        <div className="itemDetails projectItemDetails">
          <div className="itemHeader">
            <a className="itemTitleSmall" href="#" data-project-id={ project.id } title={ project.path }>{ icons } { projectName }</a>
          </div>

          <div className="itemMeta">
            <div className="itemInfo">
              <span className="chunk">{ getTruncatedString(project.formatted.get('path') as string) }</span>
              { project.is_shared ?
                <span className="chunk">
                  <span className="label">Owner: { project.owner }</span>
                </span>
                : null
              }
              { project.formatted.get('last_used') !== '' ?
                <span className="chunk">
                  { project.created ? <span className="label">Created: { project.formatted.get('created') + ' ' }</span> : null }
                  <span className="label">Last Used: { project.formatted.get('last_used') }</span>
                </span>
                : null
              }
            </div>
            { project.last_r_version || project.last_python_version || project.launch_parameters ?
              <div className="itemInfo">
                <span className="chunk">
                  { project.launch_parameters ? <span className="label">{ project.launch_parameters.cluster + ' ' }</span> : null }
                  { project.last_r_version ?  <span className="label">R { project.last_r_version + ' ' }</span> : null }
                  { project.last_python_version ? <span className="label">Python { project.last_python_version + ' ' }</span> : null }
                  { project.launch_parameters && project.launch_parameters.containerImage ?
                       <span className="label">Image { project.launch_parameters.containerImage }</span> : null }
                </span>
              </div>
              : null
            }
            { project.not_found ?
              <div className="itemInfo">
                <span className="chunk">
                  <span className="label">May Have Been Moved or Deleted</span>
                </span>
              </div>
              : null
            }
          </div>

        </div>
      </div>
    );
  }

  public navigate() {
    this.props.onNavigate();
  }
}
