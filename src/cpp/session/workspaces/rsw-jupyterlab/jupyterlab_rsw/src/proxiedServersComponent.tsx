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

export interface AccessibilityInformation {
  label: string;
  role?: string;
}

export class Server {
  readonly pid: number;
  readonly label: string;
  readonly port: number;
  readonly ip: string;

  tooltip?: string;
  proxyUri?: string;

  accessibilityInformation?: AccessibilityInformation;

  constructor(pid: number, name: string, port: number, ip: string) {
  //constructor(pid: number, name: string, tcpInfo: net.TcpInfo) {
    this.pid = pid;
    this.label = name;
    this.port = port;
    this.ip = ip;
    
    /*
    let securePort: string | undefined = urlPorts.transformPort(constants.kPortToken, tcpInfo.port);

    if (!securePort) {
      this.tooltip = 'Could not create secure url.';
    }

    let baseUrl = constants.kServerUrl || (constants.kUriScheme + ':');
    let portPath = constants.kSessionUrl + 'p/' + securePort + '/';

    this.tooltip = baseUrl + portPath;
    this.proxyUri = this.tooltip;
    //this.description = tcpInfo.address + ':' + tcpInfo.port.toString();

    this.port = tcpInfo.port;
    this.ip = tcpInfo.address;
    this.accessibilityInformation = {
      label: 'Open link for proxied server ' + name,
      role: 'link',
    };
*/
  }
};