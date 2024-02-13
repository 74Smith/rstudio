import json
from pathlib import Path

from .proxiedServersProvider import ProxiedServersProvider
from .handlers import ProxiedServersHandler, setup_handlers

try:
    from ._version import __version__
except ImportError:
    # Fallback when using the package in dev mode without installing
    # in editable mode with pip. It is highly recommended to install
    # the package from a stable release or in editable mode: https://pip.pypa.io/en/stable/topics/local-project-installs/#editable-installs
    import warnings
    warnings.warn("Importing 'workbench_jupyterlab' outside a proper installation.")
    __version__ = "dev"
from .handlers import setup_handlers

HERE = Path(__file__).parent.resolve()

with (HERE / "labextension" / "package.json").open() as f:
    labext = json.load(f)

def _jupyter_labextension_paths():
    return [{
        "src": "labextension",
        "dest": "workbench_jupyterlab"
    }]


def _jupyter_server_extension_points():
    return [{
        "module": "workbench_jupyterlab"
    }]


def _load_jupyter_server_extension(server_app):
    """Registers the API handler to receive HTTP requests from the frontend extension.

    Parameters
    ----------
    server_app: jupyterlab.labapp.LabApp
        JupyterLab application instance
    """
    url_path = "workbench-jupyterlab"
    setup_handlers(server_app.web_app, url_path)
    name = "workbench_jupyterlab"
    server_app.log.info(f"Registered {name} server extension")

#load_jupyter_server_extension = _load_jupyter_server_extension
#provider = ProxiedServersProvider()