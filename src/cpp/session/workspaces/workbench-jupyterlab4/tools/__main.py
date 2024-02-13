"""
  __main.py
 
  Copyright (C) 2022 by Posit Software, PBC
 
"""

import tornado

from jupyter_server.serverapp import ServerApp
from workbench_jupyterlab import _load_jupyter_server_extension

# Starts a local server, used to attach a debugger
if __name__ == "__main__":
    server_app = ServerApp()
    server_app.allow_remote_access = True
    server_app.log_level='DEBUG'

    # Initialise config file and setup the app
    server_app.initialize()
    
    # Load the handlers
    _load_jupyter_server_extension(server_app)

    # Start tornado server
    tornado.ioloop.IOLoop.instance().start()
