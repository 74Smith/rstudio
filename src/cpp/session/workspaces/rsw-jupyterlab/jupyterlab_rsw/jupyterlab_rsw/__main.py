from distutils.debug import DEBUG
from jupyterlab_server import LabServerApp
import tornado
from notebook.notebookapp import NotebookApp

from jupyter_server.serverapp import ServerApp
# Update this import to reflect your package name
from jupyterlab_rsw import load_jupyter_server_extension

# Starts a local server, used to attach a debugger
if __name__ == "__main__":
    server_app = ServerApp()
    #notebookapp = NotebookApp()
    #NotebookApp.password = 'bcd'
    #NotebookApp.allow_remote_access = True
    server_app.allow_remote_access = True
    server_app.log_level='DEBUG'

    # Initialise config file and setup the app
    #notebookapp.initialize()
    server_app.initialize()
    #server_app.initialize()
    
    # Load the handlers
    load_jupyter_server_extension(server_app)

    # Start tornado server
    server_app.web_app.listen(8889)
    tornado.ioloop.IOLoop.instance().start()