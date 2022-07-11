"""
  __main.py
 
  Copyright (C) 2022 by RStudio, PBC
 
"""

from distutils.debug import DEBUG
from jupyterlab_server import LabServerApp
import jupyterlab_server
import tornado
from notebook.notebookapp import NotebookApp

from jupyter_server.serverapp import ServerApp
from workbench_jupyterlab import load_jupyter_server_extension

# Starts a local server, used to attach a debugger
if __name__ == "__main__":
    server_app = ServerApp()
    server_app.allow_remote_access = True
    server_app.log_level='DEBUG'

    # Initialise config file and setup the app
    server_app.initialize()
    #server_app.initialize()
    
    # Load the handlers
    load_jupyter_server_extension(server_app)

    # Start tornado server
    server_app.web_app.listen(8889)
    tornado.ioloop.IOLoop.instance().start()
