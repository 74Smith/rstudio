import { ProxiedServersComponent, Server } from './proxiedServersComponent';

import { ReactWidget } from '@jupyterlab/apputils';
import React from 'react';

export class RStudioWorkbenchWidget extends ReactWidget {
  constructor() {
    super();
    this.addClass('jp-RStudioWorkbenchWidget');
  }

  private getRunningServers(): Array<Server> {
    let server = new Server(11111, 'Test Server 1', '5343', '127.0.0.1');
    let server2 = new Server(22222, 'Quarto Server', '4334', '127.0.0.1');
    return  [ server, server2 ];
  }

  render(): JSX.Element {
    return (
        <ProxiedServersComponent servers={...this.getRunningServers()} />
    )
    return <ProxiedServersComponent servers={...this.getRunningServers()} />;
  }
}

