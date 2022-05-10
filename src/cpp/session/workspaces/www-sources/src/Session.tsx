/*
 * Session.tsx
 *
 * Copyright (C) 2022 by RStudio, PBC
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

import { ISession } from './client/Interface';
import React, { RefObject } from 'react';

import { CSSTransition } from 'react-transition-group';

import Model, { AutoJoinSessionEvent, SetPendingAutoJoinEvent } from './client/Model';
import { getTruncatedString } from './utils';

import './Session.css';

interface ISessionProps {
   launcher: boolean;
   onQuit: (session: ISession) => void;
   onNavigate: (session: ISession, newTab?: boolean) => void;
   onSuspend: (session: ISession) => void;
   onRelabel: (session: ISession) => void;
   onInfo: (session: ISession) => void;
   remote: Model;
   session: ISession;
   suspending: boolean;
   transitioning: boolean;
}

interface ISessionState {
   href: string;
   selected: boolean;
   showAutoJoinOverlay: boolean;
   showAutoJoinIndicator: boolean;
}

/* CSSTransition updates */

const sizeToContent = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current?.parentElement) return;
  const rect = (ref.current.parentElement).getBoundingClientRect();
  for (const child of ref.current.children as HTMLCollectionOf<HTMLDivElement>) {
    child.style.setProperty('--top', `${rect.top}px`);
    child.style.setProperty('--right', `${document.body.offsetWidth - rect.right}px`);
    child.style.setProperty('--bottom', `${document.body.offsetHeight - rect.bottom}px`);
    child.style.setProperty('--left', `${rect.left}px`);
  }
  /*
  ref.current.style.outline = '1px solid var(--primary)';
  ref.current.style.inset = '0';
  ref.current.style.position = 'absolute';
  ref.current.style.opacity = '';
  */
};

const sizeFull = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current) return;
  for (const child of ref.current.children as HTMLCollectionOf<HTMLDivElement>) {
    child.style.setProperty('--top', ''); 
    child.style.setProperty('--right', '');
    child.style.setProperty('--bottom', '');
    child.style.setProperty('--left', '');
  }
};

const hide = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current) return;
};

export default class Session extends React.Component<ISessionProps, ISessionState> {

  private overlay = React.createRef<HTMLDivElement>();

  constructor(props: ISessionProps) {
    super(props);
    this.state = {
      href: props.session.url || '#',
      selected: false,
      showAutoJoinOverlay: false,
      showAutoJoinIndicator: false // set in componentDidMount to force an update for CSS transition
    };

    // Bind callbacks so we can use 'this' correctly in event handlers
    this.showInfo = this.showInfo.bind(this);
    this.navigate = this.navigate.bind(this);
    this.quit = this.quit.bind(this);
    this.suspend = this.suspend.bind(this);
    this.relabel = this.relabel.bind(this);
    this.onAutoJoinSession = this.onAutoJoinSession.bind(this);
    this.onSetAutoJoinSession = this.onSetAutoJoinSession.bind(this);
  }

  public static sessionStatus(launcher: boolean, session: ISession, suspending: boolean) {
    // Compute status
    let status = '';
    if (session.running) {
      if (
        launcher &&
            (session.job_status === 'Finished' ||
               typeof session.jobs === 'undefined' ||
               session.jobs.length === 0)
      ) {
        // In launcher mode, a running session should have a running job. If it doesn't,
        // something is out of sync; presume that the job has been killed.
        status = 'killed';
      } else if (session.executing) {
        status = 'executing';
      } else {
        status = session.workbench == 'RStudio' ? 'idle' : 'active';
      }
    } else {
      if (session.job_status === 'Pending') {
        // Session is not running yet
        status = 'pending';
      } else if (session.job_status === 'Running') {
        // Job is running but session isn't; we are probably either starting up or shutting down
        // (but no way to tell which one from here)
        status = 'preparing';
      } else {
        status = 'suspended';
      }
    }

    if (suspending && status !== 'suspended') {
      status = 'suspending';
    }

    return status;
  }

  private onNewProps(props: ISessionProps) {
    const session = props.session;

    if (props.launcher) {
      // only allow direct link opening of launcher sessions is already active, otherwise we need to prompt
      const status = Session.sessionStatus(props.launcher, session, props.suspending);
      if (status === 'executing' || status === 'idle' || status === 'active') {
        let url = session.url;

        // There's a job running for this session, so we can navigate there directly.
        // R sessions need to inform the IDE that they were launched with the launcher
        if (!!session.workbench && session.workbench === 'RStudio') {
          url = url + '?launcher=1';
        }

        this.setState({ href: url });
      }
    } else {
      this.setState({ href: session.url });
    }
  }

  private onAutoJoinSession(evt: Event) {
    const { session } = (evt as AutoJoinSessionEvent);
    this.setState({ showAutoJoinOverlay: session.id === this.props.session.id });
  }

  private onSetAutoJoinSession (evt: Event) {
    const { newSession } = (evt as SetPendingAutoJoinEvent);
    this.setState({ showAutoJoinIndicator: newSession?.id === this.props.session.id });
  }

  public componentDidMount() {
    this.onNewProps(this.props);

    // this disables the transition effect. This is temporarily commented-out
    // until we add a user pref that allows this to be enabled/disabled by the user
    // this.props.remote.addEventListener('auto-join-session', this.onAutoJoinSession);
    this.props.remote.addEventListener('set-pending-auto-join', this.onSetAutoJoinSession);
    this.setState({ showAutoJoinIndicator: this.props.remote.isSessionPendingAutoJoin(this.props.session.id) });
  }

  public componentWillUnmount() {
    // this.props.remote.removeEventListener('auto-join-session', this.onAutoJoinSession);
    this.props.remote.removeEventListener('set-pending-auto-join', this.onSetAutoJoinSession);
  }

  public render() {
    const session = this.props.session;
    const status = Session.sessionStatus(this.props.launcher, session, this.props.suspending);

    // reset link state on session suspend
    const suspendClick = (e: React.MouseEvent<HTMLButtonElement>) => {
      if (this.props.launcher) {
        this.setState({ href: '#' });
      }
      this.suspend(e);
    };

    const nameFormatted = session.formatted.get('display_name') as string;

    const suspendResumeButton =
         !!session.workbench &&
         session.running &&
         status !== 'killed' &&
         session.workbench === 'RStudio' ? (
             <button
               aria-label={ 'Suspend ' + nameFormatted }
               className="action"
               onClick={ suspendClick }
               style={ { padding: '0px' } }
             >
               <span className="infoIcon bi-pause-circle"></span>
               <span className="actionTitle">Suspend</span>
             </button>
           ) : null;

    let iconType = 'rstudio';
    if (!!session.workbench && session.workbench.toLowerCase().indexOf('jupyter') !== -1) {
      iconType = 'jupyterNotebook';
    } else if (!!session.workbench && session.workbench.toLowerCase().indexOf('vs') !== -1) {
      iconType = 'vsCode';
    }

    const iconClass = 'itemImage ' + iconType;

    const isNewSession = new Date().getTime() - new Date(session.created).getTime() < 1000;
    if (isNewSession) {
      // we want to remove a class based on static data after an amount of time
      // so a simple one time forceUpdate feels appropriate in this circumstance
      setTimeout(() => this.forceUpdate(), 2000);
    }

    // a very simple outline class instead of doing fancy animations
    // as it scales with accessibility and meshes with other styles
    const newOutline = isNewSession ? 'newListItem' : '';

    const transitionClass =
      !this.state.showAutoJoinOverlay && 
      (!!this.props.transitioning || status === 'suspending') ? 'transitioning' : '';

    const truncName = getTruncatedString(nameFormatted);

    const lastUsedBlock =
         !!session.r_version &&
         iconType !== 'jupyterNotebook' &&
         iconType !== 'vsCode' &&
         (session.formatted.get('last_used') as string)?.length > 0 ? (
             <span className="chunk uppercased">
               <span className="label">last used: { session.formatted.get('last_used') }</span>
             </span>
           ) : null;

    const sessionLink =
      <span className="itemTitle" title={ nameFormatted }>
        { truncName }
      </span>;

    return (
      <div 
        role="listitem" 
        aria-label={ nameFormatted } 
        className={ `${transitionClass}${ this.state.showAutoJoinIndicator ? ' pending-auto-join' : ''}` } 
      >
        <div 
          className={ `listItem navigable ${newOutline}` } 
          onClick={ this.navigate }
        >
          <div className={ iconClass } />
          <div className="itemDetails">
            <div className="itemHeader">
              <a 
                rstudio-session-link={ session.url }
                href={ session.url } 
                rel="noreferrer" 
                target="_blank"
                onClick={ e => { e.preventDefault(); } }
              >{ sessionLink }</a>
              <div className="actionBar inline showTitles smallBar">
                <button
                  aria-label={ 'Info on ' + nameFormatted }
                  className="action"
                  onClick={ this.showInfo }
                  style={ { padding: '0px' } }
                >
                  <span className="infoIcon bi-info-circle" />
                  <span className="actionTitle"> Info</span>
                </button>
                { session.workbench === 'RStudio' && (
                  <button
                    aria-label={ 'Rename ' + nameFormatted }
                    className="action"
                    onClick={ this.relabel }
                    style={ { padding: '0px' } }
                  >
                    <span className="infoIcon bi-pencil" />
                    <span className="actionTitle"> Rename</span>
                  </button>
                ) }
                { suspendResumeButton }
                <button
                  aria-label={ 'Quit ' + nameFormatted }
                  className="action"
                  onClick={ this.quit }
                  style={ { padding: '0px' } }
                >
                  <span className="infoIcon bi-power" />
                  <span className="actionTitle"> Quit</span>
                </button>
              </div>
            </div>

            <div className="itemMeta">
              <div className="itemInfo">
                <span className={ `chunk status-tag ${status}` }>{ status }</span>
                <span className="chunk">
                  { !!session.r_version &&
                              iconType !== 'jupyterNotebook' &&
                              iconType !== 'vsCode' && <span>R { session.r_version }</span> }
                  { session.r_version_label ? '(' + session.r_version_label + ')' : '' }
                </span>
              </div>
              <div className="itemInfo">
                <span className="chunk">
                  { getTruncatedString(session.formatted.get('working_dir') as string) }
                </span>
                <span className="chunk uppercased">
                  <span className="label">
                              created: { session.formatted.get('created') }
                  </span>
                </span>
                { lastUsedBlock }
              </div>
            </div>
          </div>
          <div className={ `auto-join-indicator${ this.state.showAutoJoinIndicator ? ' visible' : '' }` }>
            <span className="bi-arrow-right-circle-fill"/>
          </div>
          <CSSTransition
            in={ this.state.showAutoJoinOverlay }
            appear
            unmountOnExit
            nodeRef={ this.overlay }
            timeout={ 2000 }
            onEnter={ ()=>{ sizeToContent(this.overlay); } }
            onEntering={ ()=>sizeFull(this.overlay) }
            onExiting={ ()=>sizeToContent(this.overlay) }
            onExited={ ()=>hide(this.overlay) }
          >
            <div className="session-transition" ref={ this.overlay }>
              <div className="underlay"/>
              <div className="listItem transition-container" >
                <div className={ iconClass } />
                <div className="itemDetails">
                  <div className="itemHeader">
                    <span className="itemTitle" title={ nameFormatted }>
                      { truncName }
                    </span>
                  </div>
                </div>
              </div>
            </div>
          </CSSTransition>
        </div>
      </div>
    );
  }

  public relabel(e: React.MouseEvent<HTMLButtonElement>) {
    this.props.onRelabel(this.props.session);
    e.stopPropagation();
  }

  public showInfo<Type>(e: React.MouseEvent<Type>) {
    this.props.onInfo(this.props.session);
    e.stopPropagation();
  }

  public navigate<Type>(e: React.MouseEvent<Type>) {
    if (e.button !== 1 && !this.state.showAutoJoinOverlay) {
      this.props.onNavigate(this.props.session);
      e.stopPropagation();
    }
  }

  private quit(e: React.MouseEvent<HTMLButtonElement>) {
    this.props.onQuit(this.props.session);
    e.stopPropagation();
  }

  private suspend(e: React.MouseEvent<HTMLButtonElement>) {
    this.props.onSuspend(this.props.session);
    e.stopPropagation();
  }
}
