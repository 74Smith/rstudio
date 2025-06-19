/*
 * RdpLaunch.tsx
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

import { INewSession, IRecentProject, ISession } from './client/Interface';
import React from 'react';
import CSSLoader from './CSSLoader';
import DisplayModel from './client/DisplayModel';
import HomepageClient from './client/HomepageClient';
import { Alerts } from './alerts/Alerts';
import { LauncherDialog, LauncherDialogProps } from './launcher/LauncherDialog';
import { RStudio } from './client/Workbenches';

interface IRdpLaunchProps {
   display: DisplayModel;
   client: HomepageClient;
}

interface IRdpLaunchState {
   launcherDialogProps: LauncherDialogProps;
}

export default class RdpLaunch extends React.Component<IRdpLaunchProps, IRdpLaunchState> {
  private csrf: React.RefObject<HTMLInputElement>;
  private sessionId: string | null;

  constructor(props: IRdpLaunchProps) {
    super(props);

    this.csrf = React.createRef<HTMLInputElement>();

    const params = new URLSearchParams(window.location.search);
    this.sessionId = params.get('sessionId');

    this.state = {
      launcherDialogProps: { 
        title: 'New Session',
        remote: props.client,
        onDismiss: () => {
          this.setState({ launcherDialogProps: { 
            ...this.state.launcherDialogProps,
            visible: false 
          } });
        }
      }
    };
  }

  public render() {
    return (
      <div id="main">
        <CSSLoader />
        <LauncherDialog remote={ this.props.client }/>
        <Alerts />
      </div>
    );
  }

  public onCancel() {
    window.close();
  }

  public componentDidMount() {
    if (this.sessionId) {
      const session = this.props.display.model.sessions.find(s => s.id === this.sessionId);
      if (session) {
        this.resumeSession(session);
      } else {
        this.launchEmptySession();
      }
    } else {
      this.launchEmptySession();
    }
    if (this.csrf.current !== null) {
      this.csrf.current.value = this.props.client.getCsrfToken();
    }
  }

  public launchEmptySession() {
    this.launchProjectSession(null);
  }

  public resumeSession(session: ISession) {
    this.setState({ launcherDialogProps: {
      ...this.state.launcherDialogProps,
      title: `Resume ${session.display_name}`,
      workbenches: [ session.workbench ],
      workbench: session.workbench,
      defaultNames: [ session.display_name ],
      visible: true,
      session
    } });
    console.log(session);
  }

  private launchProjectSession(project: IRecentProject | null) {
    const model = this.props.display.model;

    let projectId = model.empty_project_id;
    let workingDir = '~';
    if (project !== null) {
      projectId = project.id;
      workingDir = project.path;
    }

    if (model.launcher_sessions) {
      // We're using the launcher, so open the dialog
      const workbenches = project ? (project.workbenches || [ RStudio ]) : model.workbenches;
      const defaultNames = this.props.display.newSessionName(projectId, workbenches);
      this.setState({
        launcherDialogProps: { 
          ...this.state.launcherDialogProps,
          title: `New${project ? ' Project ' : ' '}Session`,
          workbenches,
          defaultNames,
          project: project ? project : undefined,
          visible: true 
        }
      });
    } else {
      this.props.client.newSessionUrl(
        {
          launch_parameters: null,
          project_id: projectId,
          workbench: RStudio, // external workbench sessions require the launcher
          workspace: null,
          working_directory: workingDir
        },
        (newSession: INewSession) => {
          window.location.assign(newSession.url);
        }
      );
    }
  }
}
