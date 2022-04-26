# rsw-jupyterlab

This directory contains the `jupyterlab_rsw` JupyterLab plugin for integrating JupyterLab with various RSW functions. View `./jupyterlab_rsw/README.md` for detailed information about the plugin's features and requirements.

## Development

To install the extension for development, in an RSW environment with JupyterLab configured and `jupyter` on `PATH`, run the following commands in this directory: 

```
# install dependencies and the server component
pip install -ve .

# create a symlink to track development changes to the extension
jupyter labextension develop --overwrite .

# enable the server component
jupyter server extension enable jupyterlab_rsw

# Rebuild the extension Typescript
jlpm run build
```
This installs the extension's dependencies and creates a symlink from the JupyterLab source directory (likely `/usr/share/jupyter/labextensions`)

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

Official release and packaging will be handled by the Jenkins job `rsw-jupyterlab`. To test your changes against a similiar environment before commiting, navigate to this directory and run the following commands:

```
git clean -ffdx
docker build . -t build-jup-ext
docker run -u jenkins -it --mount type=bind,source="$(pwd)",target=/app build-jup-ext bash
cd app/jupyterlab_rsw
./configure
python3 -m build
```

## Releasing

The `jupyter labextension` command requires semantic versioning following the `{MAJOR}.{MINOR}.{PATCH}` pattern. All major version releases should be published to PyPI which requires manually setting the `PYPI_UPLOAD` parameter in the Jenkins job.

To ensure a clean major release number, test builds should be created with the prior release's major and minor values, only incrementing the patch number, until a manual build is run to increment the major release number. At this point, the default version parameter values in `./Jenkinsfile` should be updated to build with the major release number.
