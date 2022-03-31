# rsw-jupyterlab

This directory contains the jupyterlab_rsw JupyterLab plugin for integrating JupyterLab with various RSW functions. View `./jupyterlab_rsw/README.md` for detailed information about the plugin's features and requirements.

## Development

To install the server for development, run the following command in this directory in an RSW environment with JupyterLab configured and `jupyter` is on `PATH`:

```
jupyter labextension develop --overwrite .
```
This creates a symlink from the JupyterLab source directory (likely `/usr/share/jupyter/labextensions`)

### Packaging

To package the build, you'll need to install the `build` Python package:

```
pip install build
```

From the extension's source directory, create `dist/jupyterlab_rsw-*.whl` and install it by running:

```
python -m build
sudo pip install dist/jupyterlab_rsw-0.1.0-py3-none-any.whl
```
> `sudo` is used with pip to install the extension system wide
> it can be omitted to install on a per-user basis
