//import * as constants from './constants'
import { ProxiedServersComponent, Server } from './proxiedServersComponent';

import { ReactWidget } from '@jupyterlab/apputils';
import React from 'react';

export class RStudioWorkbenchWidget extends ReactWidget {
  /*
  private startUp: boolean = true;
  private startingServers: number[] = [];
  private ignoreServers: Map<number, string> = new Map<number, string>();
  */
  private servers: Map<number, Server[]> = new Map<number, Server[]>();

  constructor() {
    super();
    this.addClass('jp-RStudioWorkbenchWidget');
 //   this.loadRunningServers();
  }

  /*
  private ignoreProcess(pid: number, name: string): boolean {
    // If the process name is different, the PID is being re-used with a now process
    // so remove it from the ignore list
    if (this.ignoreServers.has(pid) && this.ignoreServers.get(pid) !== name) {
      this.ignoreServers.delete(pid);
    }
    return this.ignoreServers.has(pid);
  }

  private resolvePrettyName(proc: net.ListeningProcess): string {
    let isShiny: boolean = proc.args.find((value: string) => {
      return value.match('shiny::runApp')
    }) != undefined;

    if (isShiny) {
      return constants.kShinyApp;
    }

    const shortProcName: string = proc.name.split('/').pop()?.trim() || proc.name;
    if (shortProcName.match(new RegExp('python(?:[0-9](?:\\.[0-9])?)?')) || (shortProcName === 'R')) {
      if ((proc.args.length > 0) && (proc.args[0].match(new RegExp('(/|^)streamlit$')))) {
        proc.args.shift();
      }

      for (let i: number = 0; i < proc.args.length; ++i) {
        if (proc.args[i].match(new RegExp('^\\/?(?:[^/]*\\/)+[^/]*$'))) {
          let split: string[] = proc.args[i].split('/');
          if (split.length > 1) {
            return split[split.length - 2];
          }
        }
      }

      if (proc.wd !== '') {
        return proc.wd.split('/').pop() || shortProcName;
      }
    }

    return shortProcName;
  }

  private loadRunningServers(): void {
    net.getListeningProccesses().then((listeners: net.ListeningProcess[]) => {
      let changed: boolean = false;
      listeners.forEach((value: net.ListeningProcess) => {
        if (this.startUp) {
          this.ignoreServers.set(value.pid, value.name);
        } else if (!this.servers.has(value.pid) && this.startingServers.indexOf(value.pid) < 0) {
          if (!this.ignoreProcess(value.pid, value.name)) {
            changed = true;
            let name: string = this.resolvePrettyName(value);
            let servers: Server[] = [];
            value.addresses.forEach((address: net.TcpInfo) =>
              servers.push(new Server(value.pid, name, address)),
            );
            this.servers.set(value.pid, servers);
            //ps.watchForExit(value.pid, () => this.removeServer(value.pid));
          }
        }
      });
      if (changed) {
        this.render();
      }
      return this.servers;
    });
  }
  */

  private getServers(): Array<Server> {
    let serverArray: Server[] = [];

    this.servers.forEach((value: Server[], key: number) => {
      serverArray.concat(value);
    });

    return serverArray;
  }

  render(): JSX.Element {
    return (
        <ProxiedServersComponent servers={...this.getServers()} />
    )
    return <ProxiedServersComponent servers={...this.getServers()} />;
  }
}

