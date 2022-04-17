import json

from jupyter_server.base.handlers import APIHandler
from jupyter_server.utils import url_path_join

#from jupyterlab_rsw import proxied_server_provider
from jupyterlab_rsw.constants import URI_SCHEME, SESSION_URL, SERVER_URL, DEFAULT_PORT_TOKEN, PORT_TOKEN
from jupyterlab_rsw.proxiedServersProvider import ProxiedServersProvider

import tornado
from typing import Optional, Awaitable

class RouteHandler(APIHandler):
    # The following decorator should be present on all verb methods (head, get, post,
    # patch, put, delete, options) to ensure only authorized user can request the
    # Jupyter server
    @tornado.web.authenticated
    def get(self):
        self.finish(json.dumps({
            "URI_SCHEME": URI_SCHEME,
            "SESSION_URL": SESSION_URL,
            "SERVER_URL": SERVER_URL,
            "PORT_TOKEN": PORT_TOKEN
        }))

    @tornado.web.authenticated
    def post(self):
        input_data = self.get_json_body()
        data = {"greetings": "Hello {}, enjoy JupyterLab".format(input_data["name"])}
        self.finish(json.dumps(data))

class ProxiedServersHandler(APIHandler):
    def __init__(self, application, request, **kwargs):
        self.provider = kwargs.pop('provider')
        super().__init__(application, request, **kwargs)
        self.changed = False
        #self.provider.load_running_servers()

    async def prepare(self) -> Optional[Awaitable[None]]:
        self.changed = await self.provider.load_running_servers()

    def on_finish(self) -> None:
        self.changed = False

    @tornado.web.authenticated
    def get(self):
        '''
        if not self.changed:
            json_data = json.dumps({
                "changed": self.changed
            })
        else:
            '''
        json_data = self.provider.get_servers_json()
        self.finish(json_data)

def setup_handlers(web_app, url_path):
    host_pattern = ".*$"
    base_url = web_app.settings["base_url"]

    env_route_pattern = url_path_join(base_url, url_path, "envvars")
    servers_route_pattern = url_path_join(base_url, url_path, "servers")
    provider = ProxiedServersProvider()
    handlers = [(env_route_pattern, RouteHandler), (servers_route_pattern, ProxiedServersHandler, {"provider": provider})]

    web_app.add_handlers(host_pattern, handlers)

