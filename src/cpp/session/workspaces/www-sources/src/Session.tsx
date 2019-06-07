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
import SessionInfo from './SessionInfo'

interface ISessionProps {
   remote: Model;
   session: ISessionFormatted;
   transitioning: boolean;
   launcher: boolean;
   onSelection: (selected: boolean) => void;
   onQuit: () => void;
   onNavigate: () => void;
   onForceQuit: () => void;
   onSuspend: () => void;
}

interface ISessionState {
   selected: boolean;
}

export default class Session extends React.Component <ISessionProps, ISessionState> {
  private checkbox: React.RefObject<HTMLInputElement>;
  private info: React.RefObject<SessionInfo>;

  constructor(props: any) {
     super(props);
     this.state = {
        selected: false
     };

     // Bind callbacks so we can use 'this' correctly in event handlers
     this.navigate     = this.navigate.bind(this);
     this.quit         = this.quit.bind(this);
     this.showInfo     = this.showInfo.bind(this);
     this.toggleSelect = this.toggleSelect.bind(this);
     this.forceQuit    = this.forceQuit.bind(this);
     this.suspend      = this.suspend.bind(this);

     // Create reference objects for DOM elements
     this.checkbox = React.createRef<HTMLInputElement>();
     this.info     = React.createRef<SessionInfo>();
  }

  public render() {
    const session = this.props.session;

    // Compute status
//     let status = "";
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
              <span className="statusTag executing">executing</span>
            </div>
            <div className="itemInfo">
              <span className="chunk">{session.working_dir_formatted}</span>
              <span className="chunk">
                R { session.r_version }
                { session.r_version_label ? "(" + session.r_version_label + ")" : "" }
              </span>
            </div>
            <div className="itemInfo">
              <span className="chunk">CREATED: {session.created_formatted}</span>
              <span className="chunk">LAST USED: {session.last_used_formatted}</span>
            </div>

          </div>

        </div>
      </div>
    );


      {/*
      <div className="col-md-4 col-xs-6">
        <div className={ "session task " + (session.job_status ? session.job_status : "") + " " +
                        (this.props.transitioning ? "transitioning" : "") + " " +
                        (this.state.selected ? "selected" : "") }
             data-project-id={ session.project_id }>
          <img src="images/session-icon.png" className="task-icon" />
          <input className="task-checkbox" type="checkbox" 
                 name="sessionCheckboxes" 
                 ref={this.checkbox}
                 onClick={this.toggleSelect} />
          <div className="dropdown">
             <button className="dropdown-toggle" data-toggle="dropdown"
                     aria-haspopup="true" aria-expanded="false"
                     id={ "options-" + session.id }>
               <span className="glyphicon glyphicon-option-vertical" />
             </button>
             <ul className="dropdown-menu dropdown-menu-right" aria-labelledby={ "options-" + session.id }>
                {session.running && session.workbench === "RStudio" && [
                   ( <li><a href="#" onClick={this.suspend}><span className="glyphicon glyphicon-download-alt" /> Suspend</a></li> ), 
                   ( <li><a href="#" onClick={this.navigate}><span className="glyphicon glyphicon-log-in" /> Open</a></li> )
                ] }
                {session.running && session.workbench !== "RStudio" &&
                   ( <li><a href="#" onClick={this.navigate}><span className="glyphicon glyphicon-log-in" /> Open</a></li> )
                }
                {! session.running && 
                    <li><a href="#" onClick={this.navigate}><span className="glyphicon glyphicon-open" /> Resume</a></li>
                }
                <li><a href="#" onClick={this.showInfo}><span className="glyphicon glyphicon-info-sign" /> Info</a></li>
                <li role="separator" className="divider" />
                {session.workbench === "RStudio" &&
                    <li><a href="#" onClick={this.quit}><img src="images/shutdownSession.png" className="task-tools-img" /> Quit</a></li>
                }
                {session.running &&
                   <li><a href="#" onClick={this.forceQuit}><img src="images/killSession.png" className="task-tools-img" /> Force Quit</a></li>
                }
             </ul>
          </div>
          <a className="task-header task-path-display" href="#"
             title={session.display_name} 
             onClick={this.navigate}>
           { session.display_name_formatted }
          </a>
          { session.label &&
            ( <a className="task-label" href="#" onClick={this.navigate}>{ session.label }</a> )}
          <a className={ "task-info " + (session.label? "" : "no-label") }
             href="#" onClick={this.navigate}>
            { session.workbench === "RStudio" &&
            <div className="r-version">
              R { session.r_version }
              { session.r_version_label ? "(" + session.r_version_label + ")" : "" }
            </div>
            }
            { session.workbench !== "RStudio" &&
            <div className="workbench">
              { session.workbench }
            </div>
            }
            <div className="task-path-display" title={ session.working_dir }>
              { session.working_dir_formatted }
            </div>
            <div className={ "status " + status }>{status}
            {status === "Suspended" &&  
               " " + session.last_used_formatted +
               session.suspend_size_formatted ? "; " + session.suspend_size_formatted : "" } 
             </div>
          </a>
        </div>
        <SessionInfo session={session} remote={this.props.remote} ref={this.info} />
      </div>
      */}
  }

  public navigate() {
     this.props.onNavigate();
  }

  public showInfo() {
     if (this.info.current !== null) {
        this.info.current.show();
     }
  }

  public toggleSelect(e: React.MouseEvent<HTMLInputElement>) {
     this.setState({selected: this.isSelected()});
     this.props.onSelection(this.isSelected());
     return;
  }

  public isSelected(): boolean {
     return this.checkbox.current === null ? false :
        this.checkbox.current.checked;
  }

  public setSelected(selected: boolean) {
     if (this.checkbox.current !== null) {
        this.checkbox.current.checked = selected;
     }
     this.setState({selected: this.isSelected()});
  }

  private quit() {
     this.props.onQuit();
  }

  private suspend() {
     this.props.onSuspend();
  }

  private forceQuit() {
     this.props.onForceQuit();
  }
}
