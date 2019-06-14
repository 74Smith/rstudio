/*
 * Session.tsx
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

import Model from './Model'

interface ISessionProps {
   remote: Model;
   session: ISessionFormatted;
   transitioning: boolean;
   launcher: boolean;
   onQuit: () => void;
   onNavigate: () => void;
   onSuspend: () => void;
}

export default class Session extends React.Component <ISessionProps> {
  constructor(props: any) {
     super(props);
     this.state = {
        selected: false
     };

     // Bind callbacks so we can use 'this' correctly in event handlers
     this.navigate     = this.navigate.bind(this);
     this.quit         = this.quit.bind(this);
     this.suspend      = this.suspend.bind(this);
  }

  public render() {
    const session = this.props.session;

    // Compute status
    let status = "";
    if (session.running) {
       if (this.props.launcher && (
          session.job_status === "Finished" || typeof(session.jobs) === "undefined" || session.jobs.length === 0)) {
          // In launcher mode, a running session should have a running job. If it doesn't,
          // something is out of sync; presume that the job has been killed.
          status = "Killed";
       } else if (session.executing) {
          status = "Executing";
       } else {
          status = "Idle";
       }
    } else {
       if (session.job_status === "Pending") {
          // Session is not running yet
          status = "Pending";
       } else if (session.job_status === "Running") {
          // Job is running but session isn't; we are probably either starting up or shutting down
          // (but no way to tell which one from here)
          status = "Preparing";
       } else {
          status = "Suspended";
       }
    }

    const suspendResumeButton = session.running && session.workbench === "RStudio" ?
      (<button className="action suspend" onClick={this.suspend}>
        <span className="actionTitle">Suspend</span>
      </button>) : null;

    let iconType = "rstudio";
    if (!!session.workbench && session.workbench.toLowerCase().indexOf("jupyter") !== -1) {
      iconType = "jupyterNotebook";
    }

    const iconClass = "itemImage " + iconType;

    return (
      <div className="listItem">
        <div className={iconClass} />
        <div className="itemDetails">

          <div className="itemHeader">
            <a className="itemTitle" href="#" onClick={this.navigate}>{session.display_name_formatted}</a>
            <div className="actionBar inline showTitles smallBar">
              {suspendResumeButton}
              <button className="action quit" onClick={this.quit}>
                <span className="actionTitle">Quit</span>
              </button>
            </div>
          </div>

          <div className="itemMeta">
            <div className="itemInfo">
              <span className="statusTag executing">{status}</span>
            </div>
            <div className="itemInfo">
              <span className="chunk">{session.working_dir_formatted}</span>
              <span className="chunk">
                R { session.r_version }
                { session.r_version_label ? "(" + session.r_version_label + ")" : "" }
              </span>
            </div>
            <div className="itemInfo">
              <span className="chunk uppercased">created: {session.created_formatted}</span>
              <span className="chunk uppercased">last used: {session.last_used_formatted}</span>
            </div>

          </div>

        </div>
      </div>
    );
  }

  public navigate() {
     this.props.onNavigate();
  }

  private quit() {
     this.props.onQuit();
  }

  private suspend() {
     this.props.onSuspend();
  }
}
