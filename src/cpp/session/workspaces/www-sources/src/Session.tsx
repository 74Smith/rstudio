/*
 * Session.tsx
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

import Model from './Model';
import SessionInfo from './SessionInfo';
import {getTruncatedString} from './utils';

interface ISessionProps {
  launcher: boolean;
  onQuit: () => void;
  onNavigate: () => void;
  onSuspend: () => void;
  onRelabel: () => void;
  remote: Model;
  session: ISessionFormatted;
  suspending: boolean;
  transitioning: boolean;
}

interface ISessionState {
  href: string;
  selected: boolean;
}

export default class Session extends React.Component <ISessionProps, ISessionState> {
  public static sessionStatus(launcher:boolean, session:ISessionFormatted, suspending:boolean) {
    // Compute status
    let status = "";
    if (session.running) {
       if (launcher && (
          session.job_status === "Finished" || typeof(session.jobs) === "undefined" || session.jobs.length === 0)) {
          // In launcher mode, a running session should have a running job. If it doesn't,
          // something is out of sync; presume that the job has been killed.
          status = "killed";
       } else if (session.executing) {
          status = "executing";
       } else {
          status = session.workbench == "RStudio" ? "idle" : "active";
       }
    } else {
       if (session.job_status === "Pending") {
          // Session is not running yet
          status = "pending";
       } else if (session.job_status === "Running") {
          // Job is running but session isn't; we are probably either starting up or shutting down
          // (but no way to tell which one from here)
          status = "preparing";
       } else {
          status = "suspended";
       }
    }

    if (suspending && status !== "suspended") {
      status = "suspending";
    }

    return status;
  }

  private info: React.RefObject<SessionInfo>;

  constructor(props: any) {
    super(props);
    this.state = {
      href: "#",
      selected: false
    };

    // Bind callbacks so we can use 'this' correctly in event handlers
    this.showInfo     = this.showInfo.bind(this);
    this.navigate     = this.navigate.bind(this);
    this.quit         = this.quit.bind(this);
    this.suspend      = this.suspend.bind(this);
    this.relabel       = this.relabel.bind(this);

    this.info = React.createRef<SessionInfo>();
  }

  public componentWillReceiveProps(nextProps:any) {
    this.onNewProps(nextProps);
  }

  public componentDidMount() {
    this.onNewProps(this.props);
  }

  public render() {
    const session = this.props.session;
    const status = Session.sessionStatus(this.props.launcher, session, this.props.suspending);

    // reset link state on session suspend
    const suspendClick = (e:any) => {
      if (this.props.launcher) {
        this.setState({href: "#"});
      }
      this.suspend(e);
    };

    const nameFormatted = session.display_name_formatted;

    const suspendResumeButton = !!session.workbench && session.running && status !== "killed" && session.workbench === "RStudio" ?
    (<button aria-label={"Suspend " + nameFormatted} className="action suspend" onClick={suspendClick}>
        <span className="actionTitle">Suspend</span>
      </button>) : null;

    let iconType = "rstudio";
    if (!!session.workbench && session.workbench.toLowerCase().indexOf("jupyter") !== -1) {
      iconType = "jupyterNotebook";
    }
    else if (!!session.workbench && session.workbench.toLowerCase().indexOf("vs") !== -1) {
      iconType = "vsCode";
    }

    const iconClass = "itemImage " + iconType;

    const isNewSession = new Date().getTime() - new Date(session.created).getTime() < 1000;
    if (isNewSession) {
      // we want to remove a class based on static data after an amount of time
      // so a simple one time forceUpdate feels appropriate in this circumstance
      const me = this;
      setTimeout(() => me.forceUpdate(), 2000); 
    }

    // a very simple outline class instead of doing fancy animations
    // as it scales with accessibility and meshes with other styles
    const newOutline = isNewSession ? "newListItem" : "";

    const transitionClass = !!this.props.transitioning || status === "suspending" ? "transitioning" : "";

    const truncName = getTruncatedString(nameFormatted);

    const lastUsedBlock = !!session.r_version && iconType !== "jupyterNotebook" && iconType !== "vsCode" &&
                          !!session.last_used_formatted && session.last_used_formatted.length > 0 ?
      (
        <span className="chunk uppercased">
          <span className="label">last used: {session.last_used_formatted}</span>
        </span>
      ) : null;

    const sessionLink = this.state.href !== "#" ?  (
      <a className="itemTitle" href={this.state.href} title={nameFormatted}>{truncName}</a>
    ) : (
      <a className="itemTitle" href="#" title={nameFormatted} onClick={this.navigate}>{truncName}</a>
    );

    return (
      <div role="listitem" aria-label={nameFormatted} className={transitionClass}>
        <div className={`listItem navigable ${newOutline}`} onClick={this.navigate}>
          <div className={iconClass} />
          <div className="itemDetails">

            <div className="itemHeader">
              {sessionLink}
              <div className="actionBar inline showTitles smallBar">
                <button aria-label={"Info on " + nameFormatted} className="action" onClick={this.showInfo} style={{padding: '0px'}}>
                  <span className="infoIcon glyphicon glyphicon-info-sign"/>
                  <span className="actionTitle"> Info</span>
                </button>
                {session.workbench === 'RStudio' &&
                <button aria-label={"Rename " + nameFormatted} className="action" onClick={this.relabel} style={{padding: '0px'}}>
                  <span className="infoIcon glyphicon glyphicon-pencil"/>
                  <span className="actionTitle"> Rename</span>
                </button>
                }
                {suspendResumeButton}
                <button aria-label={"Quit " + nameFormatted} className="action quit" onClick={this.quit}>
                  <span className="actionTitle">Quit</span>
                </button>
              </div>
            </div>

            <div className="itemMeta">
              <div className="itemInfo">
                <span className={`chunk statusTag ${status}`}>{status}</span>
                <span className="chunk">
                  {!!session.r_version && iconType !== "jupyterNotebook" && iconType !== "vsCode" &&
                    <span>R {session.r_version}</span>
                  }
                  { session.r_version_label ? "(" + session.r_version_label + ")" : "" }
                </span>
              </div>
              <div className="itemInfo">
                <span className="chunk">{getTruncatedString(session.working_dir_formatted)}</span>
                <span className="chunk uppercased">
                  <span className="label">created: {session.created_formatted}</span>
                </span>
                {lastUsedBlock}
              </div>

            </div>

          </div>
        </div>
        <SessionInfo session={session} remote={this.props.remote} ref={this.info} />
      </div>
    );
  }

  public relabel(e:any) {
    e.cancelBubble = true;
    this.props.onRelabel();
    if (e.stopPropagation()) {
      e.stopPropagation();
    }
  }

  public showInfo(e:any) {
    e.cancelBubble = true;
    if (this.info.current !== null) {
      this.info.current.show();
    }
    if (e.stopPropagation()) {
      e.stopPropagation();
    }
  }

  public navigate(e:any) {
    e.cancelBubble = true;
    this.props.onNavigate();
    if (e.stopPropagation()) {
      e.stopPropagation();
    }
  }

  private onNewProps(props:any) {
    const session = props.session;

    if (props.launcher) {

      // only allow direct link opening of launcher sessions is already active, otherwise we need to prompt
      const status = Session.sessionStatus(props.launcher, session, props.suspending);
      if (status === "executing" || status === "idle" || status === "active") {
        let url = session.url;

        // There's a job running for this session, so we can navigate there directly.
        // R sessions need to inform the IDE that they were launched with the launcher
        if (!!session.workbench && session.workbench === "RStudio") {
          url = url + "?launcher=1";
        }

        this.setState({href: url});
      }
    } else {
      this.setState({href: session.url});
    }
  }

  private quit(e:any) {
    e.cancelBubble = true;
    this.props.onQuit();
    if (e.stopPropagation()) {
      e.stopPropagation();
    }
  }

  private suspend(e:any) {
    e.cancelBubble = true;
    this.props.onSuspend();
    if (e.stopPropagation()) {
      e.stopPropagation();
    }
  }
}
