'''
  proxiedServersProvider.py

  Copyright (C) 2022 by RStudio, PBC

'''

#from jupyterlab_rsw.constants import PORT_TOKEN
import jupyterlab_rsw.network as net
import jupyterlab_rsw.process as ps
from jupyterlab_rsw.constants import PORT_TOKEN, SERVER_URL, SESSION_URL, SHINY_APP, URI_SCHEME

import json
import os
from typing import List, Dict

class ProxiedServersProvider:
    def __init__(self):
        self.start_up: bool = True
        self.servers: Dict[int, List[Server]] = {}
        self.ignore_servers: Dict[int, str] = {}

    def ignore_process(self, pid: int, name: str) -> bool:
        # If the process name is different, this PID got re-used so remove it from the
        # ignore list.
        if pid in self.ignore_servers and self.ignore_servers[pid] != name:
            self.ignore_servers.pop(pid)

        return pid in self.ignore_servers

    def remove_server(self, pid: int):
        if pid in self.servers:
            self.servers.delete(pid)

    def get_servers_json(self):
        json_str = '{"servers": ['
        for index, s in enumerate(self.servers.values()):
            for server in s:
                if index:
                    json_str += ','
                json_str += server.to_json()
        json_str += ']}'
        return json.loads(json_str)


    async def load_running_servers(self):
        listeners: List[net.ListeningProcess] = await net.get_listening_processes()

        for process in listeners:
            if not isinstance(process, net.ListeningProcess):
                continue
            if self.start_up:
                self.ignore_servers[process.pid] = process.name
            elif process.pid not in self.servers and process.pid:
                if not self.ignore_process(process.pid, process.name):
                    name: str = resolve_pretty_name(process)
                    servers: List[Server] = []
                    for address in process.addresses:
                        servers.append(Server(process.pid, name, address))
                    self.servers[process.pid] = servers
                    ps.watch_for_exit(process.pid, self.remove_server)
        self.start_up = False

class Server:
    def __init__(self, pid: int, name: str, tcpInfo: net.TcpInfo):
        self.pid = pid
        self.label = name
        self.secure_port = self.transform_port(PORT_TOKEN, tcpInfo.port)
        if self.secure_port is None:
            self.tooltip = 'Could not create secure url.'

        #base_url = f'{SERVER_URL}' if SERVER_URL is not None else f'{URI_SCHEME}:'
        #port_path = f'{SESSION_URL}p/{self.secure_port}/'
        #self.tooltip = f'{base_url}{port_path}'
        #self.proxy_uri = self.tooltip
        #self.proxy_uri = 'fake_uri'
        self.description = f'{tcpInfo.address}:{tcpInfo.port}'
        self.ip = tcpInfo.address
        self.port = tcpInfo.port

    def transform_port(self, token, port):
        stream = os.popen(f'/usr/lib/rstudio-server/bin/rserver-url {port} {token}')
        output = stream.read()
        return output
    
    def to_json(self):
        return f'{{ "pid": "{self.pid}", "label": "{self.label}", "secure_port": "{self.secure_port}", "description": "{self.label}", "ip": "{self.ip}", "port": "{self.port}" }}'
    
def resolve_pretty_name(proc: net.ListeningProcess) -> str:
    if len([arg for arg in proc.args if 'shiny::runApp' in arg]) > 0:
        return SHINY_APP
    return proc.name.split('/').pop().strip() if '/' in proc.name else proc.name