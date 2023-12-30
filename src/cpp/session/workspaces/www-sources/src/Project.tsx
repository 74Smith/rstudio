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

interface IProjectProps {
   project: IRecentProject;
   onNavigate: () => void;
}

export default class Project extends React.Component <IProjectProps> {
  constructor(props: IProjectProps) {
    super(props);
    this.navigate = this.navigate.bind(this);
  }

  public render() {
    const project = this.props.project;
    let combinedName = project.name;
    if (project.display_name.length > 0) {
      combinedName = combinedName.concat(` (${project.display_name})`);
    }
    const truncName = getTruncatedString(combinedName);
    const projectIcon = project.is_shared ? 'projectSharedIcon' : 'projectIcon';

    return (
      <div role="listitem" aria-label={ project.name } className="listItem small navigable" onClick={ this.navigate }>
        <div className={ 'projectListIcon ' + `itemImage ${projectIcon} miniIcon` } />

        <div className="itemDetails">
          <div className="itemHeader">
            <a className="itemTitleSmall" href="#" data-project-id={ project.id } title={ project.path }>{ truncName }</a>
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
            </div>
            { project.formatted.get('last_used') !== '' ?
              <div className="itemInfo">
                <span className="chunk">
                  <span className="label">Last Used: { project.formatted.get('last_used') }</span>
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
