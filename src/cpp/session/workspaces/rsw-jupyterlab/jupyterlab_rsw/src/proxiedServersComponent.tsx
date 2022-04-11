import React from 'react';
import { addIcon } from '@jupyterlab/ui-components';

export interface Props {
  servers: Array<Server>;
}

export interface State {}

const TitleComponent = (): JSX.Element => {
  return (
    <div>
      <header>Proxied Servers</header>
    </div>
  );
};

export class ProxiedServersComponent extends React.Component<Props, State> {
  render() {
    let servers: Array<Server> = Array.from(this.props.servers);
    const serverItems = servers.map((server) =>
      <li><addIcon.react paddingRight={5}/><div className='jp-ServerName'>{server.label}</div><div className='jp-ServerInfo'>{server.ip}:{server.port}</div></li>
    );
  
    return(
      <React.Fragment>
        <TitleComponent />
        <div>
          <ul>
            {serverItems}
          </ul>
        </div>
      </React.Fragment>
    );
  }
}

export class Server {
  public readonly pid: number;
  public readonly label: string;
  public readonly port: string;
  public readonly ip: string;
  proxyUri?: string;

  constructor(pid: number, name: string, port: string, ip: string) {
    this.pid = pid;
    this.label = name;
    this.port = port;
    this.ip = ip;
  }
};