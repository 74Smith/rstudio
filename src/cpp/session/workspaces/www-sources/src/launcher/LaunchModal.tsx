/*
 * LaunchModal.tsx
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

import { IRecentProject, ISession, ILaunchError } from '../client/Interface';
import React from 'react';
import DisplayModel from '../client/DisplayModel';
import HomepageClient from '../client/HomepageClient';
import Modal, { IModalProps } from '../comps/Modal';
import SessionLauncher from '../client/SessionLauncher';
import alert from '../alerts/Alerts';

import './LaunchModal.css';
import { HomepageLauncherUI, LaunchSpecModifiedEvent, UiRenderedEvent } from '../client/Launcher';
import WorkbenchSelection from './WorkbenchSelection';
import { RStudio } from '../client/Workbenches';

export interface ILaunchModalProps extends IModalProps {
  remote: HomepageClient;
  display: DisplayModel;
  hideCancel: boolean;
  forceNav: boolean;
  onError: (error: string) => void;
  onCancel?: () => void;
  rpcUrlPrefix?: string | (() => Promise<string>)
  onLauncherUiRendered?: (info: InfoResult, uiOptions: LauncherUIOptions) => void;
  onLaunchSpecModified?: (spec: LaunchSpec) => void;
}

interface IModalState {
  title: string;
  ok: string;
  visible: boolean;
  autoJoin: boolean;
  activeWorkbench: string;
  canStartSession: boolean;
  workbenches: string[];
  hideWorkbenchSelection: boolean;
  notify: boolean;
}

function sizeToContent(el: HTMLElement | null, immediate = false) {
  if (!el) { return; }
  const range = new Range();
  range.selectNodeContents(el);
  el.style.transition = immediate ? '' : 'height 500ms var(--ease-out)';
  el.style.height = `${range.getBoundingClientRect().height}px`;
  el.style.boxSizing = 'content-box';
  el.style.overflowY = 'hidden';
  range.detach();
}

function resetSize(el: HTMLElement | null) {
  if (!el) { return; }
  el.style.transition = '';
  el.style.height = '';
  el.style.boxSizing = '';
}

export default class LaunchModal extends React.Component<ILaunchModalProps, IModalState> {
  private plugin = document.createElement('p');
  private nameFocusId = -1;
  private homepageLauncher: HomepageLauncherUI | null;
  private project: IRecentProject | null;
  private session: ISession | null;

  constructor(props: ILaunchModalProps) {
    super(props);
    this.state = {
      ok: '',
      title: '',
      visible: false,
      autoJoin: props.remote.getAutoJoin(),
      activeWorkbench: '',
      canStartSession: true,
      workbenches: [],
      hideWorkbenchSelection: true,
      notify: props.remote.getNotifyByDefault()
    };

    this.homepageLauncher = null;
    this.session = null;
    this.project = null;

    this.onDismiss = this.onDismiss.bind(this);
    this.launchProjectSession = this.launchProjectSession.bind(this);
    this.onAutoJoinInputChanged = this.onAutoJoinInputChanged.bind(this);
    this.toggleAutoJoin = this.toggleAutoJoin.bind(this);
    this.toggleNotify = this.toggleNotify.bind(this);
  }

  shouldComponentUpdate(nextProps: Readonly<ILaunchModalProps>, nextState: Readonly<IModalState>): boolean {
    const stateChanged = this.state.visible !== nextState.visible ||
      this.state.autoJoin !== nextState.autoJoin ||
      this.state.notify !== nextState.notify ||
      this.state.activeWorkbench !== nextState.activeWorkbench ||
      this.state.canStartSession !== nextState.canStartSession ||
      this.state.workbenches !== nextState.workbenches ||
      this.state.hideWorkbenchSelection !== nextState.hideWorkbenchSelection;

    const propsChanged = this.props.display !== nextProps.display ||
      this.props.hideCancel !== nextProps.hideCancel ||
      this.props.forceNav !== nextProps.forceNav ||
      this.props.rpcUrlPrefix !== nextProps.rpcUrlPrefix;

    return stateChanged || propsChanged;
  }

  private onDismiss(accepted: boolean) {
    if (accepted) {
      this.accept();
    } else {
      this.props.onCancel?.();
    }

    // hide the modal if it's currently visible
    this.setModalVisible(false);
  }

  private toggleAutoJoin() {
    const autoJoin = !this.state.autoJoin;
    this.setState({
      autoJoin
    });
    this.props.remote.setAutoJoin(autoJoin);
  }

  private onAutoJoinInputChanged(evt: React.ChangeEvent<HTMLInputElement>) {
    this.setState({
      autoJoin: evt.target.checked
    });
    this.props.remote.setAutoJoin(evt.target.checked);
  }

  private setNotify(value: boolean, permission: string | undefined) {
    if (typeof Notification === 'undefined') {
      return;
    }
    if (permission === undefined) {
      permission = Notification.permission;
    }
    if (value && permission == 'denied') {
      if (this.state.notify) {
        // This might occur when permission is granted but later revoked.
        this.setState({ notify: false });
        this.props.remote.setNotifyByDefault(false);
      }
      return;
    }
    if (permission == 'granted') {
      this.setState({ notify: value });
      this.props.remote.setNotifyByDefault(value);
      return;
    }
    Notification.requestPermission().then(result => {
      this.setNotify(value, result);
    });
  }

  private toggleNotify() {
    this.setNotify(!this.state.notify, undefined);
  }

  private onNotifyInputChanged(evt: React.ChangeEvent<HTMLInputElement>) {
    this.setNotify(evt.target.checked, undefined);
  }

  private setModalVisible(show = true) {
    this.setState({ visible: show });
  }

  public async accept() {
    // ignore if we weren't expecting a launch
    if (!this.homepageLauncher?.launcher) { return; }

    const launcher = this.homepageLauncher.launcher;

    // read the parameters for the launch; don't try to launch if we don't have any (this signals
    // that the user has requested an invalid configuration)
    const params = launcher.getLaunchSpec();
    if (!params) { return; }

    const workbench = launcher.getWorkbench();

    // infer project ID to launch and the project path
    let projectId = this.props.display.model.empty_project_id;
    let workingDir = '~';
    if (this.project) {
      projectId = this.project.id;
      workingDir = this.project.path;
    } else if (this.session) {
      projectId = this.session.working_dir;
      workingDir = this.session.working_dir;
    }

    // infer path (needed for Jupyter notebook launches)
    let path = '';
    if (this.project && !this.project.id) {
      path = this.project.path;
    }

    // infer name (needed for Jupyter notebook launches)
    let name = params.name || '';
    if (this.project && !this.project.id) {
      name = this.project.name;
    }

    const sessionLauncher = new SessionLauncher({
      remote: this.props.remote,
      workbench,
      params,
      username: this.props.display.model.systemUsername,
      projectId,
      workingDir,
      path,
      name,
      autoJoin: this.state.autoJoin,
      notify: this.state.notify
    });

    try {
      if (this.session === null) {
        await sessionLauncher.launch(this.props.forceNav);
      } else {
        await sessionLauncher.relaunch(this.session, this.props.forceNav);
      }
    } catch (err) {
      const error = err as ILaunchError;
      const properties = error.properties;
      // 'generic' means that the launcher could not parse the error, so "details" will contain new information.
      // Otherwise, the information in "details" will be already formatted and placed in "description"
      const { details, description, 'generic launcher error': generic } = properties;
      const message = error.error.message || error.message || '';

      alert({
        type: 'error',
        title: 'Session Launch Error',
        description: typeof description === 'string' ? `${message}: ${description}` : message,
        details: generic ? details : undefined
      });
    }

    // clear state for next launch
    this.homepageLauncher = null;
    this.project = null;
    this.session = null;
  }

  public async resumeSession(session: ISession) {
    // By default, we resume the session...
    let verb = 'Resume';
    if (session.running || [ 'cancelled', 'killed', 'failed', 'finished' ].includes(session.activity_state)) {
      // ... but if the session thinks it's running, we're actually doing a restore.
      verb = 'Restore';
    }
    this.setState({
      ok: verb + ' Session',
      title: verb + ' Session'
    });
    this.setModalVisible();

    this.setState({ 
      hideWorkbenchSelection: true,
      workbenches: [],
      activeWorkbench: RStudio
    });

    this.session = session;

    const awsRoles = await this.props.remote.fetchAwsRoles();
    const dbInstances = await this.props.remote.fetchDatabricksInstances();
    const snowflakeAccounts = await this.props.remote.fetchSnowflakeAccounts();

    this.homepageLauncher = new HomepageLauncherUI(this.plugin, this.props.rpcUrlPrefix ?? '..', {
      default_names: [ this.session.display_name ],
      launch_spec: this.session.launch_parameters,
      show_clusters: ShowClusterType.Interactive,
      show_workbenches: false,
      workbenches: [ RStudio ], // only R sessions may be resumed
      aws_roles: awsRoles,
      default_aws_role: this.session.launch_parameters.aws_role ?? 'None',
      databricks_instances: dbInstances,
      default_databricks_instance: this.session.launch_parameters.databricks_instance ?? 'None',
      snowflake_accounts: snowflakeAccounts,
      default_snowflake_account: this.session.launch_parameters.snowflake_account ?? 'None',
      last_used_container_images: this.props.remote.getLastUsedImages()
    });

    resetSize(this.plugin.parentElement);

    this.homepageLauncher.addEventListener('ui-rendered', evt => {
      const { info, uiOptions } = (evt as UiRenderedEvent);
      this.props.onLauncherUiRendered?.(info, uiOptions);
      this.homepageLauncher?.launcher?.name?.focus();
    });

    this.homepageLauncher.initialize();
  }

  public async launchProjectSession(
    project: IRecentProject | null,
    defaultNames: string[],
    workbenches: string[]
  ) {
    this.setState({
      ok: project === null ? 'Start Session' : 'Start Project',
      title: project === null ? 'New Session' : 'New Project Session: ' + project.name
    });
    this.setModalVisible();
    this.project = project;

    const allowedWorkbenches = (project?.workbenches || workbenches).slice();

    this.setState({ 
      activeWorkbench: '',
      workbenches: allowedWorkbenches
    });

    const awsRoles = await this.props.remote.fetchAwsRoles();
    const dbInstances = await this.props.remote.fetchDatabricksInstances();
    const snowflakeAccounts = await this.props.remote.fetchSnowflakeAccounts();

    const homepageLauncher = new HomepageLauncherUI(this.plugin, this.props.rpcUrlPrefix ?? '..', {
      default_names: defaultNames,
      launch_spec: null,
      show_clusters: ShowClusterType.Interactive,
      show_workbenches: false,
      workbenches: allowedWorkbenches,
      aws_roles: awsRoles,
      default_aws_role: this.props.remote.getDefaultAwsRole(),
      databricks_instances: dbInstances,
      default_databricks_instance: this.props.remote.getDefaultDatabricksInstance(),
      snowflake_accounts: snowflakeAccounts,
      default_snowflake_account: this.props.remote.getDefaultSnowflakeAccount(),
      last_used_container_images: this.props.remote.getLastUsedImages()
    });

    this.homepageLauncher = homepageLauncher;

    homepageLauncher.addEventListener('ui-rendered', evt => {
      const { info, uiOptions } = (evt as UiRenderedEvent);

      // perform a union on the loaded workbenches list and the supplied, allowedWorkbenches list
      const allWorkbenches = Object.keys(info.workbenches);
      const filteredWorkbenches = allowedWorkbenches.filter(workbench => allWorkbenches.includes(workbench));

      // make sure to set the active workbench automatically if there is only one available selection
      // OR
      // pick the workbench used most often in the current model
      // OR
      // pick the most-launched session type from local storage 
      const activeWorkbench = filteredWorkbenches.length === 1 ? 
        filteredWorkbenches[0] 
        :
        this.props.remote.getFavoriteWorkbench(filteredWorkbenches);

      this.setState({ 
        hideWorkbenchSelection: false,
        workbenches: filteredWorkbenches,
        activeWorkbench,
        canStartSession: homepageLauncher.launcher?.canStartSession() ?? true
      });

      if (activeWorkbench) {
        sizeToContent(this.plugin.parentElement, true);
        const launcher = this.homepageLauncher?.launcher;
        if (launcher) {
          launcher.workbench.value = activeWorkbench;
          launcher.workbench.dispatchEvent(new Event('change'));
        }
      }

      this.props.onLauncherUiRendered?.(info, uiOptions);

      // add the modified event listener AFTER the initial render
      homepageLauncher.addEventListener('launch-spec-modified', evt => {
        const { spec } = (evt as LaunchSpecModifiedEvent);
        sizeToContent(this.plugin.parentElement, filteredWorkbenches.length === 1);
        this.props.onLaunchSpecModified?.(spec);
        this.setState({ canStartSession: homepageLauncher.launcher?.canStartSession() ?? true });

        // use the current selection as a heuristic for future defaults
        this.props.remote.setDefaultAwsRole(spec.aws_role ?? '');
        this.props.remote.setDefaultDatabricksInstance(spec.databricks_instance ?? '');
        this.props.remote.setLastUsedImage(spec.cluster, spec.container_image);
        this.props.remote.setDefaultSnowflakeAccount(spec.snowflake_account ?? '');
      });
    });

    homepageLauncher.initialize();
  }

  public render() {
    const disableDismiss = !this.state.activeWorkbench || !this.state.canStartSession;
    const disableNotifications = typeof Notification === 'undefined' || Notification.permission === 'denied';
    return (
      <Modal
        title={ this.state.title }
        visible={ this.state.visible }
        acceptText={ this.state.ok }
        onDismiss={ this.onDismiss }
        disableDismiss={ disableDismiss }
        cancellable={ !this.props.hideCancel }
        maxHeight="calc(100vh - 384px)"
        autoFocus={ false }
        actions={ 
          <>
            <div 
              id="modal-auto-join-button"
              title="If enabled, the page will be automatically navigated to join the session when it is ready."
              className={ `auto-join${ this.state.autoJoin ? ' checked' : ''}${ disableDismiss? ' disabled' : ''}` }
              onClick={ this.toggleAutoJoin }
            >
              <input 
                type="checkbox" 
                role="checkbox" 
                aria-labelledby="autojoin-label"
                aria-disabled={ disableDismiss }
                checked={ this.state.autoJoin }
                onChange={ this.onAutoJoinInputChanged }
                disabled={ disableDismiss }
              />
              <span id="autojoin-label" style={ { zIndex: 100, display: 'inline-block' } }>Join session when ready</span>
            </div>
            { !disableNotifications && <div
              id="modal-notification-button"
              title="When enabled, the page will send a notification when the session is ready."
              className={ `auto-join${ this.state.notify ? ' checked' : ''}${ disableDismiss? ' disabled' : ''}` }
              onClick={ this.toggleNotify }
            >
              <input
                type="checkbox"
                role="checkbox"
                aria-label="enable notifications"
                aria-disabled={ disableDismiss }
                checked={ this.state.notify }
                onChange={ this.onNotifyInputChanged }
                disabled={ disableDismiss }
              />
              <span style={ { zIndex: 100, display: 'inline-block' } }>Notify when ready</span>
            </div> }
            <div style={ { flex: 1 } }/>
          </>
        }
      >
        { this.state.hideWorkbenchSelection ? null :
          <WorkbenchSelection
            activeWorkbench={ this.state.activeWorkbench }
            workbenches={ this.state.workbenches }
            onSelectActiveWorkbench={ activeWorkbench => { 
              this.setState({ activeWorkbench }); 
              const launcher = this.homepageLauncher?.launcher;
              if (!launcher) { return; }

              launcher.workbench.value = activeWorkbench;
              launcher.workbench.dispatchEvent(new Event('change'));
              this.setState({ canStartSession: launcher.canStartSession() });
              
              window.clearTimeout(this.nameFocusId);
            } }

          />
        }
        <div
          className="launcher-ui"
          id="launcher-ui"
          ref={ el => {
            if (this.state.activeWorkbench) {
              el?.appendChild(this.plugin);
              sizeToContent(el, this.state.workbenches.length === 1);
            } else {
              sizeToContent(el, true);
            }
          } }
        />
      </Modal>
    );
  }

}
