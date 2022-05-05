/*
 * proxiedServersComponent.tsx
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

// This file shares variables with './jupyterlab_rsw/constants.py'
import React, { Component, Fragment } from 'react';
import { launcherIcon } from '@jupyterlab/ui-components';

const TitleComponent = (props: { title: string }): JSX.Element => {
  return (
    <div>
      <header>{props.title}</header>
    </div>
  );
};

const ServerComponent = (props: { server: Server }): JSX.Element => {
  return (
    <Fragment aria-role='link' aria-label={'Open link for proxied server ' + props.server.label}>
      <a target="_blank" title={props.server.title} href={props.server.securePath}>
        <li>
          <launcherIcon.react paddingRight={5}/>
          <span className='jp-ServerName'>{props.server.label}</span>
          <span className='jp-ServerInfo'>{props.server.ip}:{props.server.port}</span>
        </li>
      </a>
    </Fragment>
  );
}

export interface Props {
  servers: Array<Server>;
}

export interface State {}

export class ProxiedServersComponent extends Component<Props, State> {
  constructor(props: { servers: Array<Server> }) {
    super(props);
  }

  render() {
    const serverItems = this.props.servers.map((server) =>
      <ServerComponent server={server} />
    );
  
    return(
      <Fragment>
        <TitleComponent title='Proxied Servers'/>
        <div>
          <ul>
            {serverItems}
          </ul>
        </div>
      </Fragment>
    );
  }
}

export class Server {
  readonly pid: number;
  readonly label: string;
  readonly port: number;
  readonly securePath: string;
  readonly ip: string;
  readonly title: string;

  constructor(pid: number, name: string, port: number, ip: string, securePath: string) {
    this.pid = pid;
    this.label = name;
    this.port = port;
    this.ip = ip;
    this.securePath = securePath;
    this.title = securePath && securePath != '' ? securePath : 'Could not create secure url.';
  }
};
