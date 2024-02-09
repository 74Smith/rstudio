# workbench-jupyterlab 4

This directory contains the JupyterLab plugins for integrating JupyterLab with various PWB functions. View `./extensions/README.md` for detailed information about the plugin's features and requirements.

Specifically, this directory contains `workbench_jupyterlab 2.x.x` which is compatible with JupyterLab 4.x.

## Development

To install the extension for development, in an PWB environment with JupyterLab 4.x configured and `jupyter` on `PATH`, run the following commands in `./extensions`. You may need to run these with `sudo` to install the extension for all users. Alternatively, you can install them only for the user you planning on testing with.

```
# install dependencies and the server component
pip install -ve .

# create a symlink to track development changes to the extension
jupyter labextension develop --overwrite .

# enable the server component
jupyter server extension enable workbench_jupyterlab

# Rebuild the extension Typescript
jlpm run build
```
This installs the extension's dependencies and creates a symlink from the JupyterLab source directory (likely `/usr/share/jupyter/labextensions`). 

After running the above commands, you can iterate on the frontend of the extension with `jlpm run build` and on the server extension with `pip install -ve .`. Alternatively, you can iterate on the server extension without PWB integration, through VS Code, by following the instructions under [[### Debugging]].

### Debugging

The frontend portion of this extension can be debugged using the browser's developer tools.

To debug the server extension, you can use VS Code and VS Code's Python extension:
* Create a symlink from `./tools/__main.py` to `./extensions/workbench_jupyterlab/.`
* Open `__main.py` in VS Code and run the file with the debugger

### Packaging

To package the build, you'll need to install the `build` Python package:

```
pip install build
```

If you want to use a custom version number to make it clear that you have your own development build installed locally, run
```
EXT_VERSION=123.4.5 node ./configure.mjs
```
to set the version in the `package.json` file. This script modifies the file, so remember to revert this change when checking in code.

From the extension's source directory, create `dist/workbench_jupyterlab-*.whl` and install it by running:

```
python -m build
sudo pip install dist/workbench_jupyterlab-0.1.0-py3-none-any.whl
```
> `sudo` is used with pip to install the extension system wide
> it can be omitted to install on a per-user basis

Official release and packaging will be handled by the Jenkins job `workbench-jupyterlab-4`. To test your changes against a similar environment before committing, navigate to this directory and run the following commands:

```
git clean -ffdx
docker build . -t build-jup-ext
docker run -u jenkins:jenkins -it --platform linux/amd64 --mount type=bind,source="$(pwd)",target=/app build-jup-ext bash
cd app
sudo chown -R jenkins:jenkins *
cd extensions
EXT_VERSION=2.99.999 node ./configure.mjs #optional if testing with custom version
jlpm install
jlpm build
python -m build
```

When the build is successful, this creates a `dist/` directory with `workbench_jupyterlab-2.99.999.tar.gz` and `workbench_jupyterlab-2.99.999-py3-none-any.whl`.

## Releasing

The `jupyter labextension` command requires semantic versioning following the `{MAJOR}.{MINOR}.{PATCH}` pattern. All major version releases should be published to PyPI which requires manually setting the `PYPI_UPLOAD` parameter in the Jenkins job.

To ensure a clean major release number, test builds should be created with the prior release's major and minor values, only incrementing the patch number, until a manual build is run to increment the major release number. At this point, the default version parameter values in `./Jenkinsfile` should be updated to build with the major release number.
