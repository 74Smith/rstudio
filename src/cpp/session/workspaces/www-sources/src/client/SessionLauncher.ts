/*
 * SessionLauncher.ts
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

/* tslint:disable:no-reference */

import { 
  INewSession,
  ISession,
  JSONPrimitive 
} from './Interface';
import HomepageClient from './HomepageClient';
import { RStudio } from './Workbenches';
import { LaunchSpec } from 'launcher/launcher_model';

export interface SessionLauncherParams {
  remote: HomepageClient
  workbench: string
  params: LaunchSpec
  username: string
  projectId: string
  workingDir: string
  path: string
  name: string
  autoJoin?: boolean;
  notify?: boolean;
}

export default class SessionLauncher {
  private remote!: HomepageClient;
  private workbench!: string;
  private params!: LaunchSpec;
  private username!: string;
  private projectId!: string;
  private workingDir!: string;
  private path!: string;
  private name!: string;
  private autoJoin = true;
  private notify = false;

  constructor({
    path = '',
    name = '',
    ...rest
  }: SessionLauncherParams) {
    Object.assign(this, {
      path,
      name,
      ...rest
    });
  }

  public async launch(forceNav = false) {
    // allocate a new session URL

    const response = await fetch('new_session_url', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json'
      },
      body: JSON.stringify({
        launch_parameters: this.params,
        name: this.name,
        path: this.path,
        project_id: this.projectId,
        workbench: this.workbench,
        working_directory: this.workingDir
      })
    });

    let responseJson: JSONPrimitive = {};
    try {
      responseJson = await response.json();
    } catch (err) {
      throw Error('There was an error parsing the response from the server');
    } 

    if (response.status !== 200) {
      // display some error string from the response here
      throw Error(`Could not allocate a new session.\n${response.statusText}\n`);
    }

    const newSession = responseJson as INewSession;
    newSession.when = Date.now();
    await this.launchSession(newSession, this.workbench, true, forceNav);
  }

  /**
    * Re-launches an existing session (i.e. resumes suspended) and
    * updates session's launch parameters
    *
    */
  public async relaunch(session: ISession, forceNav = false) {
    const response = await fetch('update_session_launch_params', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json'
      },
      body: JSON.stringify({
        launch_parameters: this.params,
        session_id: session.id
      })
    });

    if (response.status !== 200) {
      // display some error string from the response here
      throw Error(`Could not update launcher parameters.\n${response.statusText}\n`);
    }

    await this.launchSession(
      {
        id: session.id,
        project_id: session.project_id,
        url: session.url,
        when: Date.now(),
        name: this.name
      },
      RStudio,
      false,
      forceNav
    );
  }

  public async launchSession(
    newSession: INewSession,
    workbench: string,
    deleteSessionOnFailure: boolean,
    forceNav = false
  ) {
    newSession.name = this.params.name;
    await this.remote.launchSession(
      newSession,
      this.params,
      this.username,
      workbench,
      deleteSessionOnFailure,
      forceNav,
      this.autoJoin,
      this.notify
    );
  }
}
