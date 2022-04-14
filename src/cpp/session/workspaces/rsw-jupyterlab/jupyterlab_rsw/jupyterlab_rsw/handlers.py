import os
import json

from jupyter_server.base.handlers import APIHandler
from jupyter_server.utils import url_path_join

import tornado
from tornado.web import StaticFileHandler

# environment variables set by RSW
URI_SCHEME = os.getenv('RS_URI_SCHEME')
SESSION_URL = os.getenv('RS_SESSION_URL')
SERVER_URL = (os.getenv('RS_SERVER_URL')[:-1] 
    if os.getenv('RS_SERVER_URL') is not None and os.getenv('RS_SERVER_URL').endswith('/')
    else os.getenv('RS_SERVER_URL'))

# port tokens for generating secure URLs
DEFAULT_PORT_TOKEN = 'a433e59dc087'
PORT_TOKEN = (os.getenv('RS_PORT_TOKEN')
    if os.getenv('RS_PORT_TOKEN') is not None
    else DEFAULT_PORT_TOKEN)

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


def setup_handlers(web_app, url_path):
    host_pattern = ".*$"
    base_url = web_app.settings["base_url"]

    route_pattern = url_path_join(base_url, url_path, "envvars")
    handlers = [(route_pattern, RouteHandler)]
    web_app.add_handlers(host_pattern, handlers)
